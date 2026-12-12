#ifdef PENTA_HAVE_MPFR
namespace {

struct CgEntry {
    std::size_t row,column,source;
};

struct CgMatrix {
    std::vector<CgEntry> entries;
    std::vector<std::size_t> diagonal,rowBegin;
};

CgMatrix sparseCgMatrix(ScalarContext& context,const std::vector<std::size_t>& rows,
                        const std::vector<std::size_t>& columns,std::size_t n,bool requireDiagonal=true) {
    CgMatrix matrix;
    matrix.entries.reserve(rows.size());
    matrix.diagonal.assign(n,rows.size());
    matrix.rowBegin.assign(n+1,0);
    for(std::size_t i=0;i<rows.size();++i) {
        context.tick();
        if(rows[i]<1||rows[i]>n||columns[i]<1||columns[i]>n)
            throw Error(1,"Sparse coordinate indices must be inside the one-based RHS order.");
        matrix.entries.push_back({rows[i]-1,columns[i]-1,i});
    }
    std::ranges::sort(matrix.entries,{},[](const CgEntry& entry){return std::pair{entry.row,entry.column};});
    for(std::size_t i=0;i<matrix.entries.size();++i) {
        context.tick();
        const auto& entry=matrix.entries[i];
        if(i>0&&matrix.entries[i-1].row==entry.row&&matrix.entries[i-1].column==entry.column)
            throw Error(1,"Sparse solvers require unique coordinate entries.");
        if(entry.row==entry.column)matrix.diagonal[entry.row]=entry.source;
        ++matrix.rowBegin[entry.row+1];
    }
    std::partial_sum(matrix.rowBegin.begin(),matrix.rowBegin.end(),matrix.rowBegin.begin());
    if(requireDiagonal&&std::ranges::find(matrix.diagonal,rows.size())!=matrix.diagonal.end())
        throw Error(1,"The requested sparse solver or preconditioner requires every diagonal entry.");
    return matrix;
}

void checkSparseCgSpd(ScalarContext& context,const CgMatrix& matrix,const MpOdeVector& values,unsigned bits) {
    const auto n=matrix.diagonal.size();
    std::vector<std::size_t> parent(n),size(n,1);
    std::iota(parent.begin(),parent.end(),0);
    const auto root=[&](std::size_t i){
        while(parent[i]!=i) {
            parent[i]=parent[parent[i]];
            i=parent[i];
        }
        return i;
    };
    std::vector<bool> strict(n,false),anchored(n,false);
    MpFloat sum(bits),part(bits);
    for(std::size_t row=0;row<n;++row) {
        mpfr_set_zero(sum.value,1);
        for(std::size_t i=matrix.rowBegin[row];i<matrix.rowBegin[row+1];++i) {
            context.tick(1+bits/128);
            const auto& entry=matrix.entries[i];
            if(entry.column==row)continue;
            const auto start=matrix.entries.begin()+matrix.rowBegin[entry.column];
            const auto end=matrix.entries.begin()+matrix.rowBegin[entry.column+1];
            const auto mirror=std::lower_bound(start,end,row,
                [](const CgEntry& candidate,std::size_t column){return candidate.column<column;});
            const auto value=values[entry.source].value;
            if(mirror==end||mirror->column!=row||mpfr_cmp(value,values[mirror->source].value)!=0)
                throw Error(1,"Sparse CG requires both members of every symmetric off-diagonal pair.");
            if(mpfr_zero_p(value))continue;
            mpfr_abs(part.value,value,MPFR_RNDU);
            mpfr_add(sum.value,sum.value,part.value,MPFR_RNDU);
            auto a=root(row),b=root(entry.column);
            if(a!=b) {
                if(size[a]<size[b])std::swap(a,b);
                parent[b]=a;
                size[a]+=size[b];
            }
        }
        const auto diagonal=values[matrix.diagonal[row]].value;
        if(mpfr_sgn(diagonal)<=0||mpfr_cmp(diagonal,sum.value)<0)
            throw Error(1,"Sparse CG needs positive diagonals and certified weak row diagonal dominance.");
        strict[row]=mpfr_cmp(diagonal,sum.value)>0;
    }
    for(std::size_t i=0;i<n;++i)if(strict[i])anchored[root(i)]=true;
    for(std::size_t i=0;i<n;++i)
        if(!anchored[root(i)])throw Error(1,"Sparse CG needs a strictly dominant row per connected component.");
}

void cgInfNorm(mpfr_ptr result,const MpOdeVector& vec) {
    MpFloat entry(static_cast<unsigned>(mpfr_get_prec(result)));
    mpfr_set_zero(result,1);
    for(const auto& elem:vec) {
        validatePoint(elem.value);
        mpfr_abs(entry.value,elem.value,rounding);
        mpfr_max(result,result,entry.value,rounding);
    }
    validatePoint(result);
}

void cgDot(mpfr_ptr result,const MpOdeVector& a,const MpOdeVector& b) {
    mpfr_set_zero(result,1);
    for(std::size_t i=0;i<a.size();++i)
        mpfr_fma(result,a[i].value,b[i].value,result,rounding);
    validatePoint(result);
}

} // namespace
#endif

nlohmann::json ScalarContext::solveMpSparseCg(const std::vector<std::size_t>& rows,
    const std::vector<std::size_t>& columns,const std::vector<Expr>& values,const std::vector<Expr>& rhs,
    const Expr& absoluteTolerance,const Expr& relativeTolerance,unsigned digits,std::size_t maximumIterations,bool jacobi) {
#ifdef PENTA_HAVE_MPFR
    const auto n=rhs.size(),nnz=values.size();
    if(complex()||n<1||n>2048||nnz<n||nnz>12000||rows.size()!=nnz||columns.size()!=nnz||
       maximumIterations<1||maximumIterations>10000)
        throw Error(1,"Sparse CG supports 1 to 2048 real rows, up to 12000 entries and 1 to 10000 iterations.");
    const auto matrix=sparseCgMatrix(*this,rows,columns,n);
    const auto bits=workingBits(digits),guardBits=bits+48;
    auto closed=values;
    closed.insert(closed.end(),rhs.begin(),rhs.end());
    closed.push_back(absoluteTolerance);
    closed.push_back(relativeTolerance);
    if(std::ranges::any_of(closed,[&](const Expr& cell){return !symbols(cell).empty();}))
        throw Error(1,"Sparse CG coordinates, coefficients and tolerances must be closed.");
    auto working=mpOdeVector(closed.size(),bits),guarded=mpOdeVector(closed.size(),guardBits);
    MpOdeTape pointTape(*this,bits,closed,{},{},conditions());
    MpOdeTape guardTape(*this,guardBits,closed,{},{},conditions());
    pointTape.run({},working);
    guardTape.run({},guarded);
    checkSparseCgSpd(*this,matrix,working,bits);
    checkSparseCgSpd(*this,matrix,guarded,guardBits);

    auto solution=mpOdeVector(n,bits),residual=mpOdeVector(n,bits),preconditioned=mpOdeVector(n,bits),
         direction=mpOdeVector(n,bits),product=mpOdeVector(n,bits),fresh=mpOdeVector(n,guardBits);
    MpFloat residualNorm(bits),freshNorm(guardBits),rhsNorm(guardBits),threshold(guardBits);
    MpFloat rho(bits),rhoNext(bits),pivot(bits),alpha(bits),beta(bits);
    const auto atol=guarded[nnz+n].value,rtol=guarded[nnz+n+1].value;
    if(mpfr_sgn(atol)<0||mpfr_sgn(rtol)<0||mpfr_cmp_ui(rtol,1)>=0||
       (mpfr_zero_p(atol)&&mpfr_zero_p(rtol)))
        throw Error(1,"Sparse CG requires nonnegative tolerances, with 0 <= rtol < 1 and at least one positive.");
    for(std::size_t i=0;i<n;++i)
        mpfr_set(fresh[i].value,guarded[nnz+i].value,rounding);
    cgInfNorm(rhsNorm.value,fresh);
    mpfr_mul(threshold.value,rhsNorm.value,rtol,rounding);
    mpfr_max(threshold.value,threshold.value,atol,rounding);
    const auto independentResidual=[&]{
        tick((nnz+n)*(1+guardBits/128));
        for(std::size_t i=0;i<n;++i)
            mpfr_set(fresh[i].value,guarded[nnz+i].value,rounding);
        for(const auto& entry:matrix.entries) {
            mpfr_fms(fresh[entry.row].value,guarded[entry.source].value,solution[entry.column].value,
                     fresh[entry.row].value,rounding);
            mpfr_neg(fresh[entry.row].value,fresh[entry.row].value,rounding);
        }
        cgInfNorm(freshNorm.value,fresh);
        return mpfr_cmp(freshNorm.value,threshold.value)<=0;
    };
    const auto precondition=[&]{
        for(std::size_t i=0;i<n;++i) {
            if(jacobi)mpfr_div(preconditioned[i].value,residual[i].value,working[matrix.diagonal[i]].value,rounding);
            else mpfr_set(preconditioned[i].value,residual[i].value,rounding);
        }
    };
    const auto restart=[&]{
        for(std::size_t i=0;i<n;++i)mpfr_set(residual[i].value,fresh[i].value,rounding);
        precondition();
        cgDot(rho.value,residual,preconditioned);
        copyMpOdeVector(direction,preconditioned);
    };

    const char* outcome="iteration_limit";
    bool converged=independentResidual();
    if(!converged)restart();
    std::size_t iterations=0,restarts=0;
    for(;!converged&&iterations<maximumIterations;) {
        tick((nnz+8*n)*(1+bits/128));
        for(auto& cell:product)mpfr_set_zero(cell.value,1);
        for(const auto& entry:matrix.entries)
            mpfr_fma(product[entry.row].value,working[entry.source].value,direction[entry.column].value,
                     product[entry.row].value,rounding);
        cgDot(pivot.value,direction,product);
        if(mpfr_sgn(rho.value)<=0||mpfr_sgn(pivot.value)<=0) {
            outcome="nonpositive_curvature_at_working_precision";
            break;
        }
        mpfr_div(alpha.value,rho.value,pivot.value,rounding);
        for(std::size_t i=0;i<n;++i) {
            mpfr_fma(solution[i].value,alpha.value,direction[i].value,solution[i].value,rounding);
            mpfr_fms(residual[i].value,alpha.value,product[i].value,residual[i].value,rounding);
            mpfr_neg(residual[i].value,residual[i].value,rounding);
        }
        ++iterations;
        cgInfNorm(residualNorm.value,residual);
        if(mpfr_cmp(residualNorm.value,threshold.value)<=0) {
            converged=independentResidual();
            if(converged)break;
            restart();
            ++restarts;
            continue;
        }
        precondition();
        cgDot(rhoNext.value,residual,preconditioned);
        mpfr_div(beta.value,rhoNext.value,rho.value,rounding);
        for(std::size_t i=0;i<n;++i)
            mpfr_fma(direction[i].value,beta.value,direction[i].value,preconditioned[i].value,rounding);
        mpfr_set(rho.value,rhoNext.value,rounding);
    }
    if(!converged)converged=independentResidual();
    if(converged)outcome="converged";
    MpFloat relative(guardBits);
    if(!mpfr_zero_p(rhsNorm.value))mpfr_div(relative.value,freshNorm.value,rhsNorm.value,rounding);
    const auto point=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    auto entries=nlohmann::json::array();
    for(const auto& cell:solution)entries.push_back(point(cell.value));
    const auto nonzeros=std::count_if(working.begin(),working.begin()+nnz,
        [](const MpFloat& entry){return !mpfr_zero_p(entry.value);});
    return {{"entries",std::move(entries)},{"rows",n},{"columns",1},{"execution",converged?"completed":"partial"},
        {"coverage","checked_diagonally_dominant_spd"},{"representation","mpfr_sparse_solution"},
        {"verification",converged?"guard_precision_residual_test_passed":"residual_tolerance_unmet"},
        {"evidence","numerical_residual_recomputed"},{"outcome",outcome},{"converged",converged?1:0},
        {"iterations",iterations},{"restarts",restarts},{"nonzeros",nonzeros},{"working_digits",digits},
        {"diagnostic_bit_precision",guardBits},{"method","MPFR sparse conjugate gradient"},
        {"preconditioner",jacobi?"jacobi":"none"},{"input_residual_inf",point(freshNorm.value)},
        {"relative_residual_inf",point(relative.value)},{"residual_threshold",point(threshold.value)},
        {"conditions",nlohmann::json::array()}};
#else
    (void)rows;(void)columns;(void)values;(void)rhs;(void)absoluteTolerance;(void)relativeTolerance;
    (void)digits;(void)maximumIterations;(void)jacobi;
    throw Error(4,"Sparse multiple-precision CG requires the optional MPFR backend.");
#endif
}
