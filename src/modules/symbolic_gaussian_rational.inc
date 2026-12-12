namespace {

struct GaussianRational {
    Rational re=0,im=0;
    bool operator==(const GaussianRational&) const = default;
};

GaussianRational gaussianBounded(Rational re,Rational im) {
    bound(re);
    bound(im);
    return {std::move(re),std::move(im)};
}

GaussianRational gaussianAdd(const GaussianRational& a,const GaussianRational& b) {
    return gaussianBounded(a.re+b.re,a.im+b.im);
}

GaussianRational gaussianSubtract(const GaussianRational& a,const GaussianRational& b) {
    return gaussianBounded(a.re-b.re,a.im-b.im);
}

GaussianRational gaussianMultiply(const GaussianRational& a,const GaussianRational& b) {
    const Rational ac=a.re*b.re,bd=a.im*b.im,ad=a.re*b.im,bc=a.im*b.re;
    bound(ac);bound(bd);bound(ad);bound(bc);
    return gaussianBounded(ac-bd,ad+bc);
}

Rational gaussianNormSquared(const GaussianRational& a) {
    const Rational re=a.re*a.re,im=a.im*a.im;
    bound(re);bound(im);
    const Rational norm=re+im;
    bound(norm);
    return norm;
}

GaussianRational gaussianConjugate(const GaussianRational& a) {
    return {a.re,-a.im};
}

GaussianRational gaussianPower(ScalarContext& c,GaussianRational base,int exponent) {
    if(exponent<0) {
        const auto norm=gaussianNormSquared(base);
        if(norm==0)throw Error(2,"A Gaussian rational denominator is zero.");
        base=gaussianBounded(base.re/norm,-base.im/norm);
    }
    GaussianRational result{1,0};
    for(auto n=static_cast<unsigned>(std::abs(exponent));n;n/=2) {
        c.tick();
        if(n%2)result=gaussianMultiply(result,base);
        if(n>1)base=gaussianMultiply(base,base);
    }
    return result;
}

GaussianRational readGaussianRational(ScalarContext& c,const Expr& entry) {
    std::unordered_map<const Node*,GaussianRational> values;
    const auto read=[&](auto&& self,const Expr& node)->GaussianRational {
        c.tick();
        if(const auto found=values.find(node.get());found!=values.end())return found->second;
        GaussianRational result;
        switch(node->kind) {
        case Kind::rational: result.re=node->value;break;
        case Kind::imaginary: result.im=1;break;
        case Kind::sum:
            for(const auto& child:node->children)result=gaussianAdd(result,self(self,child));
            break;
        case Kind::product:
            result.re=1;
            for(const auto& child:node->children)result=gaussianMultiply(result,self(self,child));
            break;
        case Kind::power:
            result=gaussianPower(c,self(self,node->children.front()),node->exponent);
            break;
        case Kind::function:
            if(node->name=="conj"||node->name=="realpart"||node->name=="imagpart") {
                const auto input=self(self,node->children.front());
                if(node->name=="conj")result=gaussianConjugate(input);
                else result.re=node->name=="realpart"?input.re:input.im;
                break;
            }
            [[fallthrough]];
        default:
            throw Error(1,"Gaussian rationals require closed exact rational real and imaginary coordinates.");
        }
        values.emplace(node.get(),result);
        return result;
    };
    return read(read,entry);
}

std::vector<GaussianRational> readGaussianTensor(ScalarContext& c,const std::vector<Expr>& entries) {
    if(c.approximate())throw Error(1,"Exact complex tensors require Gaussian rational cells.");
    std::vector<GaussianRational> result;
    result.reserve(entries.size());
    for(const auto& entry:entries)result.push_back(readGaussianRational(c,entry));
    return result;
}

GaussianRational gaussianScale(const GaussianRational& value,const Rational& divisor) {
    return gaussianBounded(value.re/divisor,value.im/divisor);
}

void centerGaussianGroup(ScalarContext& c,std::vector<GaussianRational>& input,
                         std::size_t first,std::size_t stride,std::size_t count) {
    const auto origin=input[first];
    GaussianRational center;
    for(std::size_t k=0;k<count;++k) {
        c.tick();
        auto& value=input[first+k*stride];
        value=gaussianSubtract(value,origin);
        center=gaussianAdd(center,value);
    }
    center=gaussianScale(center,Rational(count));
    for(std::size_t k=0;k<count;++k) {
        c.tick();
        auto& value=input[first+k*stride];
        value=gaussianSubtract(value,center);
    }
}

Expr storeGaussianRational(ScalarContext& c,const GaussianRational& value) {
    const auto re=c.rational(value.re.str());
    return value.im==0?re:c.add(re,c.mul(c.rational(value.im.str()),c.parse("I")));
}

void verifyGaussianGuards(ScalarContext& c) {
    for(const auto& guard:c.conditions()) {
        const auto value=readGaussianRational(c,guard.expression);
        const bool proved=guard.relation=="nonzero"?(value.re!=0||value.im!=0):
            value.im==0&&(guard.relation=="positive"?value.re>0:
            guard.relation=="nonnegative"&&value.re>=0);
        if(!proved)throw Error(2,"A Gaussian rational source condition is false or outside its domain.");
    }
}

} // namespace

Expr ScalarContext::exactGaussian(const Expr& value,std::string_view operation) {
    if(!complex()||approximate())throw Error(1,"Gaussian rational data must be complex and exact.");
    verifyGaussianGuards(*this);
    const auto result=readGaussianRational(*this,value);
    if(operation=="realpart")return state_->number(result.re);
    if(operation=="imagpart")return state_->number(result.im);
    if(operation=="conj")return storeGaussianRational(*this,gaussianConjugate(result));
    if(operation.empty())return storeGaussianRational(*this,result);
    throw Error(1,"Unsupported Gaussian rational coordinate operation.");
}

bool ScalarContext::equalGaussian(const Expr& a,const Expr& b) {
    if(!complex()||approximate())throw Error(1,"Gaussian rational comparison requires exact complex data.");
    verifyGaussianGuards(*this);
    return readGaussianRational(*this,a)==readGaussianRational(*this,b);
}
