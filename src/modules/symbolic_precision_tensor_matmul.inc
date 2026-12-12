namespace {
template<class Reset,class Accumulate,class Finish>
void precisionTensorProduct(std::size_t rows,std::size_t inner,std::size_t columns,
                            Reset reset,Accumulate accumulate,Finish finish) {
    for(std::size_t column=0;column<columns;++column)
        for(std::size_t row=0;row<rows;++row) {
            reset(row);
            for(std::size_t k=0;k<inner;++k)accumulate(row+rows*k,k+inner*column);
            finish();
        }
}
} // namespace

std::vector<Expr> ScalarContext::precisionTensorMatmul(const std::vector<Expr>& left,const std::vector<Expr>& right,
    std::size_t rows,std::size_t inner,std::size_t columns,unsigned digits,std::string_view roundingName,
    bool integral,bool divideByInner,bool normalizedWeights) {
    if(integral&&divideByInner)
        throw Error(1,"Precision tensor means require a rational or point result.");
    if(!rows||!inner||!columns||rows>4096||inner>4096||columns>4096||
       rows*inner>4096||inner*columns>4096||rows*columns>4096||
       left.size()!=rows*inner||right.size()!=inner*columns)
        throw Error(1,"Precision tensor matmul needs compatible rank-two shapes with 1 to 4096 entries.");
    if(rows*inner*columns>65536)
        throw Error(7,"Precision tensor matmul exceeds 65536 scalar products.");
    if(!conditions().empty())throw Error(1,"Precision tensor matmul expects closed scalar cells without unresolved guards.");

    std::size_t firstWeight=0;
    if(normalizedWeights) {
        if(columns!=1||integral||divideByInner)
            throw Error(1,"A weighted tensor mean needs one normalized weight column.");
        Rational mass=0;
        for(const auto& entry:right) {
            tick();
            if(entry->kind!=Kind::rational||entry->value<0)
                throw Error(1,"Weighted tensor means require rational nonnegative weights.");
            mass+=entry->value;
            bound(mass);
        }
        if(mass!=1)throw Error(1,"The normalized weights must sum to one.");
        while(right[firstWeight]->value==0)++firstWeight;
    }

    std::vector<Expr> output;
    output.reserve(rows*columns);
    if(!digits&&complex()) {
        if(integral)throw Error(1,"A Gaussian tensor product cannot have integer-only output.");
        const auto a=readGaussianTensor(*this,left),b=readGaussianTensor(*this,right);
        GaussianRational sum;
        precisionTensorProduct(rows,inner,columns,[&](std::size_t){sum={};},[&](std::size_t i,std::size_t j){
            tick();
            sum=gaussianAdd(sum,gaussianMultiply(a[i],b[j]));
        },[&]{
            output.push_back(storeGaussianRational(*this,divideByInner?gaussianScale(sum,Rational(inner)):sum));
        });
        return output;
    }
    if(!digits) {
        const auto valid=[integral](const Expr& entry) {
            return entry->kind==Kind::rational&&(!integral||denominator(entry->value)==1);
        };
        if(complex()||approximate()||!std::all_of(left.begin(),left.end(),valid)||
           !std::all_of(right.begin(),right.end(),valid))
            throw Error(1,"Exact precision tensor matmul expects closed rational or integer cells.");
        Rational sum;
        precisionTensorProduct(rows,inner,columns,[&](std::size_t){sum=0;},[&](std::size_t a,std::size_t b){
            tick();
            const Rational term=left[a]->value*right[b]->value;
            bound(term);
            sum+=term;
            bound(sum);
        },[&]{
            if(divideByInner) {
                tick();
                sum/=inner;
                bound(sum);
            }
            output.push_back(state_->number(sum));
        });
        return output;
    }
#ifdef PENTA_HAVE_MPFR
    if(integral)throw Error(1,"Point precision tensor matmul cannot produce exact integer cells.");
    const auto bits=workingBits(digits);
    const auto mode=pointRounding(roundingName);
    if(complex()) {
#ifdef PENTA_HAVE_MPC
        const auto mpcMode=MPC_RND(mode,mode);
        const auto promote=[&](const std::vector<Expr>& input) {
            std::vector<std::pair<Expr,Expr>> components;
            components.reserve(input.size());
            evaluateComplexPoint(*this,input,bits,{},mode,&components);
            std::vector<MpComplex> points;
            points.reserve(components.size());
            for(const auto& [real,imaginary]:components) {
                tick();
                const auto re=readPoint(*real,bits,mode);
                const auto im=readPoint(*imaginary,bits,mode);
                points.emplace_back(bits);
                mpc_set_fr_fr(points.back().value,re.value,im.value,mpcMode);
            }
            return points;
        };
        const auto a=promote(left),b=promote(right);
        MpComplex sum(bits),term(bits);
        std::size_t origin=0;
        const auto unit=parse("I");
        precisionTensorProduct(rows,inner,columns,[&](std::size_t row){
            origin=row+rows*firstWeight;
            mpc_set_ui(sum.value,0,mpcMode);
        },[&](std::size_t i,std::size_t j){
            tick(4+bits/32);
            if(normalizedWeights) {
                if(right[j]->value==0)return;
                mpc_sub(term.value,a[i].value,a[origin].value,mpcMode);
                mpc_mul(term.value,term.value,b[j].value,mpcMode);
            } else mpc_mul(term.value,a[i].value,b[j].value,mpcMode);
            validatePoint(mpc_realref(term.value));
            validatePoint(mpc_imagref(term.value));
            mpc_add(sum.value,sum.value,term.value,mpcMode);
            validatePoint(mpc_realref(sum.value));
            validatePoint(mpc_imagref(sum.value));
        },[&]{
            if(divideByInner) {
                tick(4+bits/32);
                mpc_div_ui(sum.value,sum.value,static_cast<unsigned long>(inner),mpcMode);
                validatePoint(mpc_realref(sum.value));
                validatePoint(mpc_imagref(sum.value));
            }
            if(normalizedWeights)mpc_add(sum.value,sum.value,a[origin].value,mpcMode);
            output.push_back(combineComplexPoint(*this,storePoint(*this,mpc_realref(sum.value)),
                storePoint(*this,mpc_imagref(sum.value)),unit));
        });
        return output;
#else
        throw Error(4,"Complex precision tensor multiplication requires the optional MPC backend.");
#endif
    }

    const auto promote=[&](const std::vector<Expr>& input) {
        auto evaluated=evaluatePoint(input,digits,{},roundingName);
        std::vector<MpFloat> points;
        points.reserve(evaluated.size());
        for(const auto& value:evaluated) {
            tick();
            points.push_back(readPoint(*value,bits,mode));
        }
        return points;
    };
    const auto a=promote(left),b=promote(right);
    MpFloat sum(bits),term(bits);
    std::size_t origin=0;
    precisionTensorProduct(rows,inner,columns,[&](std::size_t row){
        origin=row+rows*firstWeight;
        mpfr_set_zero(sum.value,1);
    },[&](std::size_t i,std::size_t j){
        tick(2+bits/64);
        if(normalizedWeights) {
            if(right[j]->value==0)return;
            mpfr_sub(term.value,a[i].value,a[origin].value,mode);
            mpfr_mul(term.value,term.value,b[j].value,mode);
        } else mpfr_mul(term.value,a[i].value,b[j].value,mode);
        validatePoint(term.value);
        mpfr_add(sum.value,sum.value,term.value,mode);
        validatePoint(sum.value);
    },[&]{
        if(divideByInner) {
            tick(2+bits/64);
            mpfr_div_ui(sum.value,sum.value,static_cast<unsigned long>(inner),mode);
            validatePoint(sum.value);
        }
        if(normalizedWeights)mpfr_add(sum.value,sum.value,a[origin].value,mode);
        output.push_back(storePoint(*this,sum.value));
    });
    return output;
#else
    (void)roundingName;
    throw Error(4,"Point precision tensor multiplication requires the optional MPFR backend.");
#endif
}
