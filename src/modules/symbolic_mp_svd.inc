// Included after the scalar DAG, MPFR tape and dense linear-algebra helpers.
#ifdef PENTA_HAVE_MPFR
namespace {

class MpSvdJacobi {
public:
    MpSvdJacobi(MpOdeVector entries,std::size_t rows,std::size_t columns,unsigned bits)
        : b_(std::move(entries)),v_(mpOdeVector(columns*columns,bits)),rows_(rows),
          columns_(columns),bits_(bits) {
        for(const auto& entry:b_) {
            if(mpfr_zero_p(entry.value))continue;
            const auto exponent=mpfr_get_exp(entry.value);
            if(!scaleExponent_||exponent>*scaleExponent_)scaleExponent_=exponent;
        }
        for(auto& entry:b_)
            mpfr_div_2si(entry.value,entry.value,scaleExponent(),rounding);
        for(std::size_t j=0;j<columns_;++j)mpfr_set_ui(v_[j*columns_+j].value,1,rounding);
    }

    bool diagonalize(ScalarContext& context,mpfr_srcptr tolerance,mpfr_srcptr nullColumn,
                     std::size_t& sweeps) {
        constexpr std::size_t maxSweeps=64;
        MpFloat alpha(bits_),beta(bits_),gamma(bits_),delta(bits_),bound(bits_);
        MpFloat squaredCutoff(bits_),twice(bits_),magnitude(bits_),tangent(bits_),cosine(bits_),sine(bits_);
        mpfr_sqr(squaredCutoff.value,nullColumn,rounding);
        for(sweeps=1;sweeps<=maxSweeps;++sweeps) {
            bool changed=false;
            for(std::size_t j=0;j<columns_;++j)for(std::size_t k=j+1;k<columns_;++k) {
                context.tick(2*(rows_+columns_)*(1+bits_/128));
                mpfr_set_zero(alpha.value,1);
                mpfr_set_zero(beta.value,1);
                mpfr_set_zero(gamma.value,1);
                for(std::size_t i=0;i<rows_;++i) {
                    const auto a=b_[i*columns_+j].value;
                    const auto b=b_[i*columns_+k].value;
                    mpfr_fma(alpha.value,a,a,alpha.value,rounding);
                    mpfr_fma(beta.value,b,b,beta.value,rounding);
                    mpfr_fma(gamma.value,a,b,gamma.value,rounding);
                }
                // Columns below the working null cutoff are completed later.
                if(!mpfr_greater_p(alpha.value,squaredCutoff.value)||
                   !mpfr_greater_p(beta.value,squaredCutoff.value)||mpfr_zero_p(gamma.value))continue;
                mpfr_mul(bound.value,alpha.value,beta.value,rounding);
                mpfr_sqrt(bound.value,bound.value,rounding);
                mpfr_mul(bound.value,bound.value,tolerance,rounding);
                if(mpfr_cmpabs(gamma.value,bound.value)<=0)continue;

                // Stable root with |t| <= 1. This avoids division by a tiny
                // off-diagonal entry and cancellation for a large diagonal gap.
                mpfr_sub(delta.value,beta.value,alpha.value,rounding);
                mpfr_mul_2ui(twice.value,gamma.value,1,rounding);
                mpfr_hypot(magnitude.value,delta.value,twice.value,rounding);
                mpfr_abs(bound.value,delta.value,rounding);
                mpfr_add(magnitude.value,magnitude.value,bound.value,rounding);
                mpfr_div(tangent.value,twice.value,magnitude.value,rounding);
                if(mpfr_sgn(delta.value)<0)mpfr_neg(tangent.value,tangent.value,rounding);
                mpfr_set_ui(cosine.value,1,rounding);
                mpfr_hypot(cosine.value,cosine.value,tangent.value,rounding);
                mpfr_ui_div(cosine.value,1,cosine.value,rounding);
                mpfr_mul(sine.value,tangent.value,cosine.value,rounding);
                rotate(b_,rows_,j,k,cosine.value,sine.value);
                rotate(v_,columns_,j,k,cosine.value,sine.value);
                changed=true;
            }
            if(!changed)return true;
        }
        sweeps=maxSweeps;
        return false;
    }

    mpfr_exp_t scaleExponent() const { return scaleExponent_.value_or(0); }

    MpOdeVector columnNorms() const {
        auto lengths=mpOdeVector(columns_,bits_);
        for(std::size_t j=0;j<columns_;++j)for(std::size_t i=0;i<rows_;++i)
            mpfr_hypot(lengths[j].value,lengths[j].value,b_[i*columns_+j].value,rounding);
        return lengths;
    }

    void sortedFactors(ScalarContext& context,const MpOdeVector& lengths,mpfr_srcptr cutoff,
                       MpOdeVector& u,MpOdeVector& singular,MpOdeVector& v,std::size_t& rank) const {
        std::vector<std::size_t> order(columns_);
        for(std::size_t j=0;j<columns_;++j)order[j]=j;
        std::stable_sort(order.begin(),order.end(),[&](std::size_t j,std::size_t k) {
            return mpfr_greater_p(lengths[j].value,lengths[k].value)!=0;
        });
        for(std::size_t j=0;j<columns_;++j) {
            const auto column=order[j];
            for(std::size_t i=0;i<columns_;++i)
                mpfr_set(v[i*columns_+j].value,v_[i*columns_+column].value,rounding);
            if(mpfr_greater_p(lengths[column].value,cutoff)) {
                ++rank;
                mpfr_mul_2si(singular[j].value,lengths[column].value,scaleExponent(),rounding);
                for(std::size_t i=0;i<rows_;++i)
                    mpfr_div(u[i*columns_+j].value,b_[i*columns_+column].value,lengths[column].value,rounding);
            } else {
                completeColumn(context,u,j);
            }
        }
    }

private:
    void rotate(MpOdeVector& values,std::size_t rows,std::size_t j,std::size_t k,
                mpfr_srcptr cosine,mpfr_srcptr sine) const {
        MpFloat next(bits_),partial(bits_);
        for(std::size_t i=0;i<rows;++i) {
            auto a=values[i*columns_+j].value;
            auto b=values[i*columns_+k].value;
            mpfr_mul(partial.value,sine,b,rounding);
            mpfr_fms(next.value,cosine,a,partial.value,rounding);
            mpfr_mul(partial.value,cosine,b,rounding);
            mpfr_fma(b,sine,a,partial.value,rounding);
            mpfr_set(a,next.value,rounding);
        }
    }

    void completeColumn(ScalarContext& context,MpOdeVector& u,std::size_t j) const {
        auto candidate=mpOdeVector(rows_,bits_);
        MpFloat projection(bits_),norm(bits_),best(bits_),term(bits_);
        for(std::size_t axis=0;axis<rows_;++axis) {
            context.tick(4*rows_*(1+j)*(1+bits_/128));
            for(std::size_t i=0;i<rows_;++i)
                mpfr_set_ui(candidate[i].value,i==axis?1:0,rounding);
            // Two passes reduce loss of orthogonality in the null completion.
            for(unsigned pass=0;pass<2;++pass)for(std::size_t k=0;k<j;++k) {
                mpfr_set_zero(projection.value,1);
                for(std::size_t i=0;i<rows_;++i)
                    mpfr_fma(projection.value,candidate[i].value,u[i*columns_+k].value,
                             projection.value,rounding);
                for(std::size_t i=0;i<rows_;++i) {
                    mpfr_mul(term.value,projection.value,u[i*columns_+k].value,rounding);
                    mpfr_sub(candidate[i].value,candidate[i].value,term.value,rounding);
                }
            }
            mpfr_set_zero(norm.value,1);
            for(const auto& coordinate:candidate)
                mpfr_hypot(norm.value,norm.value,coordinate.value,rounding);
            if(mpfr_greater_p(norm.value,best.value)) {
                mpfr_set(best.value,norm.value,rounding);
                for(std::size_t i=0;i<rows_;++i)
                    mpfr_div(u[i*columns_+j].value,candidate[i].value,norm.value,rounding);
                if(mpfr_cmp_ui_2exp(norm.value,1,-1)>0)return;
            }
        }
    }

    MpOdeVector b_,v_;
    std::size_t rows_,columns_;
    unsigned bits_;
    std::optional<mpfr_exp_t> scaleExponent_;
};

void mpSvdOrthogonality(ScalarContext& context,const MpOdeVector& matrix,std::size_t rows,
                        std::size_t columns,mpfr_ptr output) {
    const auto bits=static_cast<unsigned>(mpfr_get_prec(output));
    MpFloat entry(bits),rowSum(bits);
    for(std::size_t i=0;i<columns;++i) {
        context.tick(rows*columns*(1+bits/128));
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<columns;++j) {
            mpfr_set_si(entry.value,i==j?-1:0,rounding);
            for(std::size_t k=0;k<rows;++k)
                mpfr_fma(entry.value,matrix[k*columns+i].value,matrix[k*columns+j].value,entry.value,rounding);
            mpfr_abs(entry.value,entry.value,rounding);
            mpfr_add(rowSum.value,rowSum.value,entry.value,rounding);
        }
        mpfr_max(output,output,rowSum.value,rounding);
    }
}

void mpSvdReconstruction(ScalarContext& context,const MpOdeVector& input,const MpOdeVector& u,
                         const MpOdeVector& singular,const MpOdeVector& v,std::size_t rows,
                         std::size_t columns,mpfr_ptr residual) {
    const auto k=singular.size();
    const auto bits=static_cast<unsigned>(mpfr_get_prec(residual));
    MpFloat entry(bits),rowSum(bits),weighted(bits);
    for(std::size_t i=0;i<rows;++i) {
        context.tick(columns*k*(1+bits/128));
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<columns;++j) {
            mpfr_neg(entry.value,input[i*columns+j].value,rounding);
            for(std::size_t a=0;a<k;++a) {
                mpfr_mul(weighted.value,u[i*k+a].value,singular[a].value,rounding);
                mpfr_fma(entry.value,weighted.value,v[j*k+a].value,entry.value,rounding);
            }
            mpfr_abs(entry.value,entry.value,rounding);
            mpfr_add(rowSum.value,rowSum.value,entry.value,rounding);
        }
        mpfr_max(residual,residual,rowSum.value,rounding);
    }
}

} // namespace
#endif

nlohmann::json ScalarContext::factorMpSvd(const Matrix& matrix,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto rows=matrix.size();
    const auto columns=matrix.empty()?0:matrix.front().size();
    if(complex()||rows<1||rows>16||columns<1||columns>16||
       std::any_of(matrix.begin(),matrix.end(),[columns](const auto& row){return row.size()!=columns;}))
        throw Error(1,"MPFR SVD needs a real matrix with 1..16 rows and 1..16 columns.");
    const auto bits=workingBits(digits);
    const auto guardBits=bits+48;
    const auto k=std::min(rows,columns);
    const auto extent=std::max(rows,columns);
    std::vector<Expr> entries,oriented;
    entries.reserve(rows*columns);
    for(const auto& row:matrix)entries.insert(entries.end(),row.begin(),row.end());
    if(std::any_of(entries.begin(),entries.end(),[&](const auto& entry){return !symbols(entry).empty();}))
        throw Error(1,"MPFR SVD requires closed real scalar expressions.");
    const bool transpose=rows<columns;
    if(transpose) {
        oriented.reserve(entries.size());
        for(std::size_t j=0;j<columns;++j)for(std::size_t i=0;i<rows;++i)
            oriented.push_back(entries[i*columns+j]);
    }
    auto working=mpOdeVector(entries.size(),bits);
    MpOdeTape(*this,bits,transpose?oriented:entries,{},{},conditions()).run({},working);
    MpSvdJacobi jacobi(std::move(working),extent,k,bits);
    MpFloat epsilon(bits),tolerance(bits),nullColumn(bits),rankThreshold(bits),qualityLimit(guardBits);
    mpfr_set_ui_2exp(epsilon.value,1,1-static_cast<long>(bits),rounding);
    mpfr_mul_ui(tolerance.value,epsilon.value,extent,rounding);
    // A nonzero normalized matrix has a largest entry in [1/2,1), so this
    // cutoff is no greater than the final scale-relative rank cutoff.
    mpfr_div_2ui(nullColumn.value,tolerance.value,1,rounding);
    std::size_t sweeps=0,rank=0;
    const bool converged=jacobi.diagonalize(*this,tolerance.value,nullColumn.value,sweeps);
    const auto lengths=jacobi.columnNorms();
    for(const auto& length:lengths)mpfr_max(rankThreshold.value,rankThreshold.value,length.value,rounding);
    mpfr_mul(rankThreshold.value,rankThreshold.value,tolerance.value,rounding);

    auto tallLeft=mpOdeVector(extent*k,bits);
    auto tallRight=mpOdeVector(k*k,bits);
    auto singular=mpOdeVector(k,bits);
    jacobi.sortedFactors(*this,lengths,rankThreshold.value,tallLeft,singular,tallRight,rank);
    mpfr_mul_2si(rankThreshold.value,rankThreshold.value,jacobi.scaleExponent(),rounding);
    const auto& u=transpose?tallRight:tallLeft;
    const auto& v=transpose?tallLeft:tallRight;

    auto input=mpOdeVector(entries.size(),guardBits);
    MpOdeTape(*this,guardBits,entries,{},{},conditions()).run({},input);
    MpFloat inputNorm(guardBits),residual(guardBits),relativeResidual(guardBits);
    MpFloat leftDefect(guardBits),rightDefect(guardBits),cap(guardBits),reciprocalCondition(guardBits);
    if(rank==k)
        mpfr_div(reciprocalCondition.value,singular.back().value,singular.front().value,rounding);
    mpSvdReconstruction(*this,input,u,singular,v,rows,columns,residual.value);
    mpSvdOrthogonality(*this,u,rows,k,leftDefect.value);
    mpSvdOrthogonality(*this,v,columns,k,rightDefect.value);
    mpMatrixNorm(inputNorm.value,input,rows,columns);
    const bool zeroInput=mpfr_zero_p(inputNorm.value)!=0;
    if(zeroInput)mpfr_set(relativeResidual.value,residual.value,rounding);
    else mpfr_div(relativeResidual.value,residual.value,inputNorm.value,rounding);
    mpfr_mul_ui(qualityLimit.value,epsilon.value,64*extent,rounding);
    mpfr_set_ui_2exp(cap.value,1,-3,rounding);
    mpfr_min(qualityLimit.value,qualityLimit.value,cap.value,rounding);
    const bool reconstructionOk=zeroInput?mpfr_zero_p(residual.value)!=0:
        !mpfr_greater_p(relativeResidual.value,qualityLimit.value);
    const bool resolved=converged && reconstructionOk &&
        !mpfr_greater_p(leftDefect.value,qualityLimit.value) &&
        !mpfr_greater_p(rightDefect.value,qualityLimit.value);
    const auto outcome=!converged?"sweep_limit_reached":!resolved?"residual_not_resolved":
                       rank<k?"numerically_rank_deficient":"factorized";
    const auto evidence=resolved?"numerical_residual_checked":"unchecked";
    const auto pointSource=[&](mpfr_srcptr value) {return source(storePoint(*this,value));};
    const auto factor=[&](const MpOdeVector& data,std::size_t rowCount,std::size_t columnCount) {
        auto values=Json::array();
        for(const auto& value:data)values.push_back(pointSource(value.value));
        return Json{{"rows",rowCount},{"columns",columnCount},{"entries",std::move(values)}};
    };
    auto result=factor(u,rows,k);
    result.update(Json{{"execution","completed"},{"representation","mpfr_svd"},{"outcome",outcome},
        {"evidence",evidence},{"verification",evidence},
        {"coverage",resolved?"complete_for_declared_scope":"candidate_only"},{"approximate",true},
        {"method","MPFR economy one-sided Jacobi SVD"},{"working_digits",digits},{"bit_precision",bits},
        {"diagnostic_bit_precision",guardBits},{"rounding","nearest_even"},
        {"converged",converged},{"sweeps",sweeps},{"estimated_numerical_rank",rank},
        {"numerical_rank_threshold",pointSource(rankThreshold.value)},{"quality_threshold",pointSource(qualityLimit.value)},
        {"reciprocal_condition_estimate",pointSource(reciprocalCondition.value)},
        {"input_norm_inf",pointSource(inputNorm.value)},{"input_residual_inf",pointSource(residual.value)},
        {"relative_residual_inf",pointSource(relativeResidual.value)},
        {"u_orthogonality_defect_inf",pointSource(leftDefect.value)},
        {"v_orthogonality_defect_inf",pointSource(rightDefect.value)},{"conditions",Json::array()},
        {"singular_values",factor(singular,k,1)},{"v",factor(v,columns,k)}});
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    result["provenance_conditions"]=std::move(guards);
    result["text"]="MPFR SVD estimated rank "+std::to_string(rank)+". Relative input residual "+
        mpLinearShort(relativeResidual.value)+". "+outcome+".";
    return result;
#else
    (void)matrix;
    (void)digits;
    throw Error(4,"Multiple-precision SVD requires the optional MPFR backend.");
#endif
}
