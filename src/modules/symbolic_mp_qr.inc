// Included after the scalar DAG, MPFR tape and dense linear-algebra helpers.
#ifdef PENTA_HAVE_MPFR
namespace {

class MpQrFactors {
public:
    MpQrFactors(MpOdeVector input,std::size_t rows,std::size_t columns,unsigned bits)
        : r(std::move(input)), q(mpOdeVector(rows*std::min(rows,columns),bits)),
          permutation(columns), rows_(rows), columns_(columns), economy_(std::min(rows,columns)),
          bits_(bits), vectors_(mpOdeVector(rows*economy_,bits)), scales_(mpOdeVector(economy_,bits)) {
        for(std::size_t j=0;j<columns;++j)permutation[j]=j;
    }

    void factor(ScalarContext& context) {
        MpFloat norm(bits_),best(bits_),squared(bits_);
        for(std::size_t k=0;k<economy_;++k) {
            context.tick((rows_-k)*(columns_-k)*(1+bits_/128));
            std::size_t pivot=k;
            mpfr_set_zero(best.value,1);
            for(std::size_t j=k;j<columns_;++j) {
                mpfr_set_zero(norm.value,1);
                for(std::size_t i=k;i<rows_;++i)
                    mpfr_hypot(norm.value,norm.value,r[i*columns_+j].value,rounding);
                if(mpfr_greater_p(norm.value,best.value)) {
                    pivot=j;
                    mpfr_set(best.value,norm.value,rounding);
                }
            }
            if(mpfr_zero_p(best.value))break;
            if(pivot!=k) {
                std::swap(permutation[k],permutation[pivot]);
                for(std::size_t i=0;i<rows_;++i)
                    mpfr_swap(r[i*columns_+k].value,r[i*columns_+pivot].value);
            }

            // Normalizing first avoids forming a reflector with a square of the
            // scale of the original column. Adding the sign prevents cancellation.
            const bool negative=mpfr_sgn(r[k*columns_+k].value)<0;
            for(std::size_t i=k;i<rows_;++i)
                mpfr_div(vectors_[k*rows_+i].value,r[i*columns_+k].value,best.value,rounding);
            auto diagonal=vectors_[k*rows_+k].value;
            mpfr_add_si(diagonal,diagonal,negative?-1:1,rounding);
            mpfr_set_zero(squared.value,1);
            for(std::size_t i=k;i<rows_;++i) {
                const auto v=vectors_[k*rows_+i].value;
                mpfr_fma(squared.value,v,v,squared.value,rounding);
            }
            mpfr_ui_div(scales_[k].value,2,squared.value,rounding);
            apply(context,k,r,columns_,k+1);
            if(!negative)mpfr_neg(best.value,best.value,rounding);
            mpfr_set(r[k*columns_+k].value,best.value,rounding);
            for(std::size_t i=k+1;i<rows_;++i)mpfr_set_zero(r[i*columns_+k].value,1);
        }
        for(std::size_t i=0;i<economy_;++i)mpfr_set_ui(q[i*economy_+i].value,1,rounding);
        for(std::size_t k=economy_;k--!=0;)
            if(!mpfr_zero_p(scales_[k].value))apply(context,k,q,economy_,0);
    }

    MpOdeVector r,q;
    std::vector<std::size_t> permutation;

private:
    void apply(ScalarContext& context,std::size_t k,MpOdeVector& target,
               std::size_t width,std::size_t firstColumn) const {
        MpFloat projection(bits_),term(bits_);
        for(std::size_t j=firstColumn;j<width;++j) {
            context.tick(2*(rows_-k)*(1+bits_/128));
            mpfr_set_zero(projection.value,1);
            for(std::size_t i=k;i<rows_;++i)
                mpfr_fma(projection.value,vectors_[k*rows_+i].value,target[i*width+j].value,
                         projection.value,rounding);
            mpfr_mul(projection.value,projection.value,scales_[k].value,rounding);
            for(std::size_t i=k;i<rows_;++i) {
                mpfr_mul(term.value,vectors_[k*rows_+i].value,projection.value,rounding);
                mpfr_sub(target[i*width+j].value,target[i*width+j].value,term.value,rounding);
                validatePoint(target[i*width+j].value);
            }
        }
    }

    std::size_t rows_,columns_,economy_;
    unsigned bits_;
    MpOdeVector vectors_,scales_;
};

void mpQrThresholds(const MpOdeVector& input,std::size_t rows,std::size_t columns,
                    unsigned bits,mpfr_ptr rank,mpfr_ptr quality) {
    const auto guardBits=static_cast<unsigned>(mpfr_get_prec(rank));
    MpFloat scale(guardBits),epsilon(guardBits),cap(guardBits);
    const auto extent=std::max(rows,columns);
    mpMatrixNorm(scale.value,input,rows,columns);
    mpfr_set_ui_2exp(epsilon.value,1,1-static_cast<long>(bits),rounding);
    mpfr_mul(rank,scale.value,epsilon.value,rounding);
    mpfr_mul_ui(rank,rank,extent,rounding);
    mpfr_mul_ui(quality,epsilon.value,64*extent,rounding);
    mpfr_set_ui_2exp(cap.value,1,-3,rounding);
    mpfr_min(quality,quality,cap.value,rounding);
}

std::size_t mpQrRank(const MpQrFactors& factors,std::size_t columns,std::size_t economy,mpfr_srcptr threshold) {
    std::size_t rank=0;
    while(rank<economy&&mpfr_cmpabs(factors.r[rank*columns+rank].value,threshold)>0)++rank;
    return rank;
}

void mpQrDefects(ScalarContext& context,const MpQrFactors& factors,const MpOdeVector& input,
                 std::size_t rows,std::size_t columns,mpfr_ptr residual,mpfr_ptr orthogonality) {
    const auto economy=std::min(rows,columns);
    const auto bits=static_cast<unsigned>(mpfr_get_prec(residual));
    MpFloat entry(bits),rowSum(bits);
    for(std::size_t i=0;i<rows;++i) {
        context.tick(columns*economy*(1+bits/128));
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<columns;++j) {
            mpfr_neg(entry.value,input[i*columns+factors.permutation[j]].value,rounding);
            for(std::size_t k=0;k<economy;++k)
                mpfr_fma(entry.value,factors.q[i*economy+k].value,factors.r[k*columns+j].value,
                         entry.value,rounding);
            mpfr_abs(entry.value,entry.value,rounding);
            mpfr_add(rowSum.value,rowSum.value,entry.value,rounding);
        }
        mpfr_max(residual,residual,rowSum.value,rounding);
    }

    for(std::size_t i=0;i<economy;++i) {
        context.tick(rows*economy*(1+bits/128));
        mpfr_set_zero(rowSum.value,1);
        for(std::size_t j=0;j<economy;++j) {
            mpfr_set_si(entry.value,i==j?-1:0,rounding);
            for(std::size_t k=0;k<rows;++k)
                mpfr_fma(entry.value,factors.q[k*economy+i].value,factors.q[k*economy+j].value,
                         entry.value,rounding);
            mpfr_abs(entry.value,entry.value,rounding);
            mpfr_add(rowSum.value,rowSum.value,entry.value,rounding);
        }
        mpfr_max(orthogonality,orthogonality,rowSum.value,rounding);
    }
}

bool mpQrQuality(ScalarContext& context,const MpQrFactors& factors,const MpOdeVector& source,
                 std::size_t rows,std::size_t columns,mpfr_srcptr tolerance,
                 mpfr_ptr relativeResidual,mpfr_ptr orthogonality,mpfr_ptr absoluteResidual=nullptr) {
    const auto bits=static_cast<unsigned>(mpfr_get_prec(relativeResidual));
    MpFloat residual(bits),sourceScale(bits);
    mpQrDefects(context,factors,source,rows,columns,residual.value,orthogonality);
    mpMatrixNorm(sourceScale.value,source,rows,columns);
    if(absoluteResidual)mpfr_set(absoluteResidual,residual.value,rounding);
    if(mpfr_zero_p(sourceScale.value)) {
        mpfr_set(relativeResidual,residual.value,rounding);
        if(!mpfr_zero_p(residual.value))return false;
    } else mpfr_div(relativeResidual,residual.value,sourceScale.value,rounding);
    return !mpfr_greater_p(relativeResidual,tolerance)&&!mpfr_greater_p(orthogonality,tolerance);
}

} // namespace
#endif

nlohmann::json ScalarContext::factorMpQr(const Matrix& matrix,unsigned digits) {
#ifdef PENTA_HAVE_MPFR
    using Json=nlohmann::json;
    const auto rows=matrix.size();
    const auto columns=matrix.empty()?0:matrix.front().size();
    if(complex()||rows<1||rows>16||columns<1||columns>16||
       std::any_of(matrix.begin(),matrix.end(),[columns](const auto& row){return row.size()!=columns;}))
        throw Error(1,"MPFR QR needs a real matrix with 1..16 rows and 1..16 columns.");
    const auto bits=workingBits(digits);
    const auto guardBits=bits+48;
    const auto economy=std::min(rows,columns);
    std::vector<Expr> entries;
    entries.reserve(rows*columns);
    for(const auto& row:matrix)entries.insert(entries.end(),row.begin(),row.end());
    if(std::any_of(entries.begin(),entries.end(),[&](const auto& entry){return !symbols(entry).empty();}))
        throw Error(1,"MPFR QR requires closed real scalar expressions.");

    auto input=mpOdeVector(entries.size(),bits);
    MpOdeTape(*this,bits,entries,{},{},conditions()).run({},input);
    MpFloat rankThreshold(guardBits),qualityLimit(guardBits);
    mpQrThresholds(input,rows,columns,bits,rankThreshold.value,qualityLimit.value);

    MpQrFactors factors(std::move(input),rows,columns,bits);
    factors.factor(*this);
    const auto numericalRank=mpQrRank(factors,columns,economy,rankThreshold.value);

    // Evaluate the original expressions again and check both identities
    // against the stored factors using separate guard-precision arithmetic.
    auto guarded=mpOdeVector(entries.size(),guardBits);
    MpOdeTape(*this,guardBits,entries,{},{},conditions()).run({},guarded);
    MpFloat residual(guardBits),relativeResidual(guardBits),orthogonality(guardBits),sourceScale(guardBits);
    const bool resolved=mpQrQuality(*this,factors,guarded,rows,columns,qualityLimit.value,
                                    relativeResidual.value,orthogonality.value,residual.value);
    mpMatrixNorm(sourceScale.value,guarded,rows,columns);
    const auto outcome=!resolved?"residual_not_resolved":
                       numericalRank==economy?"factorized":"numerically_rank_deficient";
    const auto evidence=resolved?"numerical_residual_checked":"unchecked";
    const auto pointSource=[&](mpfr_srcptr value) {return source(storePoint(*this,value));};
    Json result={{"execution","completed"},{"representation","mpfr_qr"},{"outcome",outcome},
        {"evidence",evidence},{"verification",evidence},
        {"coverage",resolved?"complete_for_declared_scope":"candidate_only"},
        {"method","MPFR column-pivoted Householder QR"},{"working_digits",digits},{"bit_precision",bits},
        {"diagnostic_bit_precision",guardBits},{"rounding","nearest_even"},{"estimated_numerical_rank",numericalRank},
        {"numerical_rank_threshold",pointSource(rankThreshold.value)},{"quality_threshold",pointSource(qualityLimit.value)},
        {"input_norm_inf",pointSource(sourceScale.value)},{"input_residual_inf",pointSource(residual.value)},
        {"relative_residual_inf",pointSource(relativeResidual.value)},
        {"orthogonality_defect_inf",pointSource(orthogonality.value)},{"conditions",Json::array()},
        {"rows",rows},{"columns",economy},{"entries",Json::array()},
        {"r",{{"rows",economy},{"columns",columns},{"entries",Json::array()}}},
        {"permutation",Json::array()}};
    for(const auto& value:factors.q)result["entries"].push_back(pointSource(value.value));
    for(std::size_t i=0;i<economy*columns;++i)
        result["r"]["entries"].push_back(pointSource(factors.r[i].value));
    for(const auto column:factors.permutation)result["permutation"].push_back(column+1);
    auto guards=Json::array();
    for(const auto& guard:conditions())
        guards.push_back({{"relation",guard.relation},{"expression",source(guard.expression)}});
    result["provenance_conditions"]=std::move(guards);
    result["text"]="MPFR QR estimated rank "+std::to_string(numericalRank)+
        ". Relative input residual "+mpLinearShort(relativeResidual.value)+
        " and orthogonality defect "+mpLinearShort(orthogonality.value)+".";
    return result;
#else
    (void)matrix;
    (void)digits;
    throw Error(4,"Multiple-precision QR requires the optional MPFR backend.");
#endif
}
