std::vector<Expr> ScalarContext::normalizedTensorWeights(const std::vector<Expr>& weights,std::size_t count) {
    if(!count||count>4096||weights.size()!=count)
        throw Error(1,"Weights must match the number of entries in the reduction group.");
    Rational sum=0;
    for(const auto& entry:weights) {
        tick();
        if(entry->kind!=Kind::rational||entry->value<0)
            throw Error(1,"Weights must be exact nonnegative rational numbers.");
        sum+=entry->value;
        bound(sum);
    }
    if(sum==0)throw Error(1,"Weights must have positive total mass.");
    std::vector<Expr> normalized;
    normalized.reserve(count);
    for(const auto& entry:weights) {
        tick();
        const Rational fraction=entry->value/sum;
        bound(fraction);
        normalized.push_back(state_->number(fraction));
    }
    return normalized;
}

std::vector<Expr> ScalarContext::precisionTensorMoment(const std::vector<Expr>& input,
    std::size_t rows,std::size_t inner,unsigned digits,std::string_view roundingName,bool sample,unsigned order,
    const std::vector<Expr>& inputWeights) {
    if(order<2||order>8||(sample&&order!=2)||(complex()&&order%2!=0))
        throw Error(1,"Use central-moment order 2..8 for real data or an even radial order for complex data.");
    if(!rows||!inner||inner>4096||rows>4096/inner||input.size()!=rows*inner)
        throw Error(1,"Precision tensor moments require 1 to 4096 cells in nonempty groups.");
    if(sample&&inner<2)throw Error(1,"Sample variance requires at least two entries per group.");
    if(!conditions().empty())
        throw Error(1,"Precision tensor moments expect closed scalar cells without unresolved guards.");
    if(sample&&!inputWeights.empty())throw Error(1,"Weighted tensor moments use population normalization.");
    const auto weights=inputWeights.empty()?std::vector<Expr>{}:normalizedTensorWeights(inputWeights,inner);
    const auto skip=[&](std::size_t k) {return !weights.empty()&&weights[k]->value==0;};
    std::size_t first=0;
    while(skip(first))++first;
    const auto divisor=weights.empty()?inner-static_cast<std::size_t>(sample):1;
    std::vector<Expr> output;
    output.reserve(rows);
    if(!digits&&complex()) {
        auto values=readGaussianTensor(*this,input);
        for(std::size_t row=0;row<rows;++row) {
            if(weights.empty())centerGaussianGroup(*this,values,row,rows,inner);
            else {
                const auto origin=values[row+rows*first];
                GaussianRational center;
                for(std::size_t k=0;k<inner;++k) {
                    tick();
                    if(skip(k))continue;
                    auto& cell=values[row+rows*k];
                    cell=gaussianSubtract(cell,origin);
                    center=gaussianAdd(center,gaussianMultiply(cell,{weights[k]->value,0}));
                }
                for(std::size_t k=0;k<inner;++k) {
                    tick();
                    if(!skip(k))values[row+rows*k]=gaussianSubtract(values[row+rows*k],center);
                }
            }
            Rational total=0;
            for(std::size_t k=0;k<inner;++k) {
                tick();
                if(skip(k))continue;
                const auto norm=gaussianNormSquared(values[row+rows*k]);
                Rational power=norm;
                for(unsigned exponent=1;exponent<order/2;++exponent) {
                    tick();
                    power*=norm;
                    bound(power);
                }
                if(!weights.empty())power*=weights[k]->value;
                bound(power);
                total+=power;
                bound(total);
            }
            total/=divisor;
            bound(total);
            output.push_back(state_->number(total));
        }
        return output;
    }
    if(!digits) {
        if(approximate()||!std::all_of(input.begin(),input.end(),
                                                  [](const auto& x){return x->kind==Kind::rational;}))
            throw Error(1,"Exact precision tensor moments expect rational entries.");
        for(std::size_t row=0;row<rows;++row) {
            const auto& origin=input[row+rows*first]->value;
            Rational center=0;
            for(std::size_t k=0;k<inner;++k) {
                tick();
                if(skip(k))continue;
                Rational shifted=input[row+rows*k]->value-origin;
                if(!weights.empty())shifted*=weights[k]->value;
                bound(shifted);
                center+=shifted;
                bound(center);
            }
            if(weights.empty())center/=inner;
            bound(center);
            Rational sum=0;
            for(std::size_t k=0;k<inner;++k) {
                tick();
                if(skip(k))continue;
                const Rational residual=input[row+rows*k]->value-origin-center;
                bound(residual);
                Rational power=residual*residual;
                bound(power);
                for(unsigned exponent=2;exponent<order;++exponent) {
                    tick();
                    power*=residual;
                    bound(power);
                }
                if(!weights.empty())power*=weights[k]->value;
                bound(power);
                sum+=power;
                bound(sum);
            }
            sum/=divisor;
            bound(sum);
            output.push_back(state_->number(sum));
        }
        return output;
    }
#ifdef PENTA_HAVE_MPFR
    const auto bits=workingBits(digits);
    const auto mode=pointRounding(roundingName);
    std::vector<MpFloat> re,im;
    re.reserve(input.size());
    if(complex()) {
#ifdef PENTA_HAVE_MPC
        std::vector<std::pair<Expr,Expr>> components;
        evaluateComplexPoint(*this,input,bits,{},mode,&components);
        im.reserve(input.size());
        for(const auto& [real,imaginary]:components) {
            tick(2);
            re.push_back(readPoint(*real,bits,mode));
            im.push_back(readPoint(*imaginary,bits,mode));
        }
#else
        throw Error(4,"Multiprecision complex tensor variance requires the optional MPC backend.");
#endif
    } else {
        const auto evaluated=evaluatePoint(input,digits,{},roundingName);
        for(const auto& entry:evaluated) {
            tick();
            re.push_back(readPoint(*entry,bits,mode));
        }
    }
    std::vector<MpFloat> pointWeights;
    pointWeights.reserve(weights.size());
    for(const auto& weight:weights) {
        tick(1+bits/32);
        pointWeights.emplace_back(bits);
        MpRational rational(weight->value);
        mpfr_set_q(pointWeights.back().value,rational.value,mode);
    }
    const auto addTerm=[&](mpfr_ptr accumulator,mpfr_srcptr value,std::size_t k) {
        if(pointWeights.empty())mpfr_add(accumulator,accumulator,value,mode);
        else mpfr_fma(accumulator,value,pointWeights[k].value,accumulator,mode);
        validatePoint(accumulator);
    };
    MpFloat center(bits),residual(bits),term(bits),sum(bits),component(bits);
    const auto shiftedCenter=[&](const std::vector<MpFloat>& coordinates,std::size_t row,MpFloat& mean) {
        auto origin=coordinates[row+rows*first].value;
        mpfr_set_zero(mean.value,1);
        for(std::size_t k=0;k<inner;++k) {
            tick(2+bits/64);
            if(skip(k))continue;
            mpfr_sub(residual.value,coordinates[row+rows*k].value,origin,mode);
            validatePoint(residual.value);
            addTerm(mean.value,residual.value,k);
        }
        if(weights.empty())mpfr_div_ui(mean.value,mean.value,static_cast<unsigned long>(inner),mode);
    };
    const auto centeredPowers=[&](const std::vector<MpFloat>& coordinates,std::size_t row) {
        shiftedCenter(coordinates,row,center);
        const auto origin=coordinates[row+rows*first].value;
        mpfr_set_zero(component.value,1);
        for(std::size_t k=0;k<inner;++k) {
            tick(3+bits/32);
            if(skip(k))continue;
            mpfr_sub(residual.value,coordinates[row+rows*k].value,origin,mode);
            mpfr_sub(residual.value,residual.value,center.value,mode);
            if(order==2)mpfr_sqr(term.value,residual.value,mode);
            else {
                tick(2+bits/32);
                mpfr_pow_ui(term.value,residual.value,order,mode);
            }
            validatePoint(term.value);
            addTerm(component.value,term.value,k);
        }
    };
    const auto radialPowers=[&](std::size_t row) {
        MpFloat imaginaryCenter(bits),imaginaryResidual(bits);
        shiftedCenter(re,row,center);
        shiftedCenter(im,row,imaginaryCenter);
        mpfr_set_zero(sum.value,1);
        for(std::size_t k=0;k<inner;++k) {
            tick(9+bits/16);
            if(skip(k))continue;
            const auto index=row+rows*k;
            mpfr_sub(residual.value,re[index].value,re[row+rows*first].value,mode);
            mpfr_sub(residual.value,residual.value,center.value,mode);
            mpfr_sub(imaginaryResidual.value,im[index].value,im[row+rows*first].value,mode);
            mpfr_sub(imaginaryResidual.value,imaginaryResidual.value,imaginaryCenter.value,mode);
            mpfr_sqr(term.value,imaginaryResidual.value,mode);
            mpfr_fma(term.value,residual.value,residual.value,term.value,mode);
            mpfr_pow_ui(term.value,term.value,order/2,mode);
            validatePoint(term.value);
            addTerm(sum.value,term.value,k);
        }
    };
    for(std::size_t row=0;row<rows;++row) {
        if(!im.empty()&&order>2)radialPowers(row);
        else {
            centeredPowers(re,row);
            mpfr_set(sum.value,component.value,mode);
            if(!im.empty()) {
                centeredPowers(im,row);
                mpfr_add(sum.value,sum.value,component.value,mode);
            }
        }
        validatePoint(sum.value);
        mpfr_div_ui(sum.value,sum.value,static_cast<unsigned long>(divisor),mode);
        validatePoint(sum.value);
        output.push_back(storePoint(*this,sum.value));
    }
    return output;
#else
    (void)roundingName;
    throw Error(4,"Point precision tensor moments require the optional MPFR backend.");
#endif
}