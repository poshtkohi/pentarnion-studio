// Included after the MPFR tape and dense linear-algebra helpers.
#ifdef PENTA_HAVE_MPFR
namespace {

class MpSymmetricJacobi {
public:
    MpSymmetricJacobi(MpOdeVector input, std::size_t order, unsigned bits)
        : a(std::move(input)), q(mpOdeVector(order*order,bits)), n(order), precision(bits) {
        for(std::size_t i=0;i<n;++i) mpfr_set_ui(q[i*n+i].value,1,rounding);
    }

    bool diagonalize(ScalarContext& context, mpfr_srcptr tolerance, unsigned& sweeps) {
        MpFloat largest(precision);
        while(true) {
            context.tick(n*n);
            mpfr_set_zero(largest.value,1);
            for(std::size_t p=0;p<n;++p)
                for(std::size_t k=p+1;k<n;++k)
                    if(mpfr_cmpabs(a[p*n+k].value,largest.value)>0)
                        mpfr_abs(largest.value,a[p*n+k].value,rounding);
            if(mpfr_cmp(largest.value,tolerance)<=0) return true;
            if(sweeps==80) return false;
            ++sweeps;
            for(std::size_t p=0;p<n;++p)
                for(std::size_t k=p+1;k<n;++k)
                    if(mpfr_cmpabs(a[p*n+k].value,tolerance)>0) {
                        context.tick(n*(1+precision/128));
                        rotate(p,k);
                    }
        }
    }

    MpOdeVector a,q;

private:
    void rotate(std::size_t p,std::size_t k) {
        MpFloat tau(precision), t(precision), c(precision), s(precision), one(precision),
                temporary(precision), oldLeft(precision);
        mpfr_set_ui(one.value,1,rounding);
        const auto off=a[p*n+k].value;
        mpfr_sub(tau.value,a[k*n+k].value,a[p*n+p].value,rounding);
        mpfr_div(tau.value,tau.value,off,rounding);
        mpfr_div_2ui(tau.value,tau.value,1,rounding);
        mpfr_hypot(t.value,tau.value,one.value,rounding);
        mpfr_abs(temporary.value,tau.value,rounding);
        mpfr_add(t.value,t.value,temporary.value,rounding);
        mpfr_ui_div(t.value,1,t.value,rounding);
        if(mpfr_sgn(tau.value)<0) mpfr_neg(t.value,t.value,rounding);
        mpfr_hypot(c.value,one.value,t.value,rounding);
        mpfr_ui_div(c.value,1,c.value,rounding);
        mpfr_mul(s.value,t.value,c.value,rounding);
        mpfr_mul(temporary.value,t.value,off,rounding);
        mpfr_sub(a[p*n+p].value,a[p*n+p].value,temporary.value,rounding);
        mpfr_add(a[k*n+k].value,a[k*n+k].value,temporary.value,rounding);
        mpfr_set_zero(off,1);
        mpfr_set_zero(a[k*n+p].value,1);
        const auto rotatePair=[&](mpfr_ptr left,mpfr_ptr right) {
            mpfr_set(oldLeft.value,left,rounding);
            mpfr_mul(temporary.value,s.value,right,rounding);
            mpfr_fms(left,c.value,oldLeft.value,temporary.value,rounding);
            mpfr_mul(temporary.value,s.value,oldLeft.value,rounding);
            mpfr_fma(right,c.value,right,temporary.value,rounding);
        };
        for(std::size_t i=0;i<n;++i) {
            if(i!=p&&i!=k) {
                rotatePair(a[i*n+p].value,a[i*n+k].value);
                mpfr_set(a[p*n+i].value,a[i*n+p].value,rounding);
                mpfr_set(a[k*n+i].value,a[i*n+k].value,rounding);
            }
            rotatePair(q[i*n+p].value,q[i*n+k].value);
        }
    }

    std::size_t n;
    unsigned precision;
};

void mpEigenDefects(ScalarContext& context,const MpOdeVector& input,const MpOdeVector& values,
                    const MpOdeVector& vectors,std::size_t n,unsigned bits,
                    mpfr_ptr residual,mpfr_ptr orthogonality) {
    auto defects=mpOdeVector(n*n,bits);
    auto gram=mpOdeVector(n*n,bits);
    for(std::size_t i=0;i<n;++i) for(std::size_t j=0;j<n;++j) {
        context.tick(n*(1+bits/128));
        const auto entry=i*n+j;
        mpfr_mul(defects[entry].value,values[j].value,vectors[entry].value,rounding);
        mpfr_neg(defects[entry].value,defects[entry].value,rounding);
        mpfr_set_si(gram[entry].value,i==j?-1:0,rounding);
        for(std::size_t k=0;k<n;++k) {
            mpfr_fma(defects[entry].value,input[i*n+k].value,vectors[k*n+j].value,defects[entry].value,rounding);
            mpfr_fma(gram[entry].value,vectors[k*n+i].value,vectors[k*n+j].value,gram[entry].value,rounding);
        }
    }
    mpMatrixNorm(residual,defects,n,n);
    mpMatrixNorm(orthogonality,gram,n,n);
}

}
#endif

nlohmann::json ScalarContext::solveMpSymmetricEigen(const Matrix& matrix,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto n=matrix.size();
    if(complex()||n==0||n>16||std::any_of(matrix.begin(),matrix.end(),[n](const auto& row){return row.size()!=n;}))
        throw Error(1,"MPFR symmetric eigenanalysis requires a real square matrix of order 1..16.");
    const auto bits=workingBits(digits);
    const auto guardBits=bits+48;
    std::vector<Expr> entries;
    entries.reserve(n*n);
    for(const auto& row:matrix) entries.insert(entries.end(),row.begin(),row.end());
    for(const auto& entry:entries)
        if(!symbols(entry).empty()) throw Error(1,"MPFR symmetric eigenanalysis requires closed real entries.");

    auto guarded=mpOdeVector(n*n,guardBits);
    MpOdeTape(*this,guardBits,entries,{},{},conditions()).run({},guarded);
    for(std::size_t i=0;i<n;++i) for(std::size_t j=i+1;j<n;++j) {
        const auto difference=sub(matrix[i][j],matrix[j][i]);
        const bool exactlyUnequal=exact(difference)&&sign(difference).value_or(0)!=0;
        if(exactlyUnequal||!mpfr_equal_p(guarded[i*n+j].value,guarded[j*n+i].value))
            throw Error(1,"mpeigsym requires symmetric input. Opposite off-diagonal entries differ.");
    }

    MpFloat scale(bits), tolerance(bits);
    auto working=mpOdeVector(n*n,bits);
    for(const auto& entry:guarded)
        if(mpfr_cmpabs(entry.value,scale.value)>0) mpfr_abs(scale.value,entry.value,rounding);
    if(!mpfr_zero_p(scale.value))
        for(std::size_t i=0;i<guarded.size();++i)
            mpfr_div(working[i].value,guarded[i].value,scale.value,rounding);
    mpfr_set_ui_2exp(tolerance.value,1,-static_cast<long>(bits),rounding);

    MpSymmetricJacobi factor(std::move(working),n,bits);
    unsigned sweeps=0;
    const bool converged=factor.diagonalize(*this,tolerance.value,sweeps);
    std::vector<std::size_t> permutation(n);
    for(std::size_t i=0;i<n;++i) permutation[i]=i;
    std::stable_sort(permutation.begin(),permutation.end(),[&](auto i,auto j){
        return mpfr_less_p(factor.a[i*n+i].value,factor.a[j*n+j].value)!=0;
    });
    auto values=mpOdeVector(n,bits);
    auto vectors=mpOdeVector(n*n,bits);
    for(std::size_t j=0;j<n;++j) {
        const auto sourceColumn=permutation[j];
        mpfr_mul(values[j].value,scale.value,factor.a[sourceColumn*n+sourceColumn].value,rounding);
        validatePoint(values[j].value);
        for(std::size_t i=0;i<n;++i) mpfr_set(vectors[i*n+j].value,factor.q[i*n+sourceColumn].value,rounding);
    }

    MpFloat norm(guardBits),residual(guardBits),relative(guardBits),orthogonality(guardBits),limit(guardBits),cap(guardBits);
    mpEigenDefects(*this,guarded,values,vectors,n,guardBits,residual.value,orthogonality.value);
    mpMatrixNorm(norm.value,guarded,n,n);
    if(mpfr_zero_p(norm.value)) mpfr_set(relative.value,residual.value,rounding);
    else mpfr_div(relative.value,residual.value,norm.value,rounding);
    mpfr_mul_ui(limit.value,tolerance.value,128*n,rounding);
    mpfr_set_ui_2exp(cap.value,1,-3,rounding);
    mpfr_min(limit.value,limit.value,cap.value,rounding);
    const bool resolved=converged&&mpfr_lessequal_p(relative.value,limit.value)&&
        mpfr_lessequal_p(orthogonality.value,limit.value);
    const auto* evidence=resolved?"numerical_residual_checked":"unchecked";
    const auto pointSource=[&](mpfr_srcptr value){return source(storePoint(*this,value));};
    Json result={{"execution","completed"},{"representation","mpfr_eigen_symmetric"},
        {"outcome",resolved?"diagonalized":"residual_not_resolved"},{"evidence",evidence},{"verification",evidence},
        {"coverage",resolved?"complete_for_declared_scope":"candidate_only"},
        {"method","MPFR cyclic symmetric Jacobi"},{"working_digits",digits},{"sweeps",sweeps},{"bit_precision",bits},
        {"diagnostic_bit_precision",guardBits},{"rounding","nearest_even"},{"quality_threshold",pointSource(limit.value)},
        {"input_residual_inf",pointSource(residual.value)},{"relative_residual_inf",pointSource(relative.value)},
        {"orthogonality_defect_inf",pointSource(orthogonality.value)},{"conditions",Json::array()},
        {"rows",n},{"columns",1},{"entries",Json::array()},
        {"vectors",{{"rows",n},{"columns",n},{"entries",Json::array()}}}};
    for(const auto& entry:values) result["entries"].push_back(pointSource(entry.value));
    for(const auto& entry:vectors) result["vectors"]["entries"].push_back(pointSource(entry.value));
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    result["provenance_conditions"]=std::move(guards);
    result["text"]="MPFR symmetric eigenanalysis. Relative residual "+mpLinearShort(relative.value)+
        " and eigenvector orthogonality defect "+mpLinearShort(orthogonality.value)+".";
    return result;
#else
    (void)matrix;
    (void)digits;
    throw Error(4,"Multiple-precision symmetric eigenanalysis requires the optional MPFR backend.");
#endif
}