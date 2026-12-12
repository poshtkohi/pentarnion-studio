// Certified polynomial operations in extensions of Q and prime fields.
namespace polynomial_field {

Rational rationalNode(const Json& graph) {
    if(graph.at("kind")!="rational")
        throw Error(1,"A polynomial exponent must be an exact integer.");
    return Rational(Integer(graph.at("numerator").get<std::string>()))/
        Integer(graph.at("denominator").get<std::string>());
}

class NmodPolynomial {
public:
    explicit NmodPolynomial(std::int64_t prime) { nmod_poly_init(value,static_cast<ulong>(prime)); }
    ~NmodPolynomial() { nmod_poly_clear(value); }
    NmodPolynomial(const NmodPolynomial&)=delete;
    NmodPolynomial& operator=(const NmodPolynomial&)=delete;
    nmod_poly_t value;
};

struct NativeFiniteFactors {
    explicit NativeFiniteFactors(const nmod_poly_t modulus) {
        fq_nmod_ctx_init_modulus(context,modulus,"a");
        fq_nmod_poly_init(polynomial,context);
        fq_nmod_init(coefficient,context);
        fq_nmod_poly_factor_init(factors,context);
    }
    ~NativeFiniteFactors() {
        fq_nmod_poly_factor_clear(factors,context);
        fq_nmod_clear(coefficient,context);
        fq_nmod_poly_clear(polynomial,context);
        fq_nmod_ctx_clear(context);
    }
    NativeFiniteFactors(const NativeFiniteFactors&)=delete;
    NativeFiniteFactors& operator=(const NativeFiniteFactors&)=delete;
    fq_nmod_ctx_t context;
    fq_nmod_poly_t polynomial;
    fq_nmod_t coefficient;
    fq_nmod_poly_factor_t factors;
};

class PrimeExtensionField {
public:
    PrimeExtensionField(ScalarContext& context,const Json& request,std::string generator)
        : context_(context),prime_(request.at("prime").get<std::int64_t>()),field_(context,prime_),
          modulus_(prime_),generator_(std::move(generator)) {
        if(request.contains("lower")||request.contains("upper")||request.contains("complex_box"))
            throw Error(1,"A prime-field extension does not use a real or complex embedding selector.");
        const auto& inputs=request.at("modulus");
        if(!inputs.is_array()||inputs.size()<3||inputs.size()>9)
            throw Error(1,"Prime-field extension polynomials have degree 2 to 8.");
        for(const auto& input:inputs) {
            context_.tick();
            defining_.push_back(reduce(rational(context_,input)));
        }
        if(defining_.back()==0)
            throw Error(1,"The leading extension-modulus coefficient vanishes in the prime field.");
        const auto inverse=field_.reciprocal(reduce(defining_.back()));
        for(std::size_t i=0;i<defining_.size();++i) {
            defining_[i]=field_.multiply(reduce(defining_[i]),inverse);
            nmod_poly_set_coeff_ui(modulus_.value,static_cast<slong>(i),
                                   static_cast<ulong>(reduce(defining_[i])));
        }
        if(!nmod_poly_is_irreducible(modulus_.value))
            throw Error(1,"The extension modulus is reducible over the selected prime field.");
    }

    std::int64_t characteristic() const { return prime_; }
    std::size_t degree() const { return defining_.size()-1; }
    Number coefficientValue(const Json& graph) {
        if(graph.at("kind")=="symbol"&&graph.at("id")==generator_)return Number{Polynomial{0,1}};
        return Number{Polynomial{Rational(reduce(rationalNode(graph)))}};
    }

    Number add(const Number& left,const Number& right) {
        Polynomial result(std::max(left.coefficients.size(),right.coefficients.size()));
        for(std::size_t i=0;i<result.size();++i) {
            context_.tick();
            result[i]=field_.add(reduce(coefficient(left.coefficients,i)),reduce(coefficient(right.coefficients,i)));
        }
        return Number{std::move(result)};
    }

    Number negate(const Number& value) {
        auto coefficients=value.coefficients;
        for(auto& entry:coefficients)entry=field_.negate(reduce(entry));
        return Number{std::move(coefficients)};
    }

    Number multiply(const Number& left,const Number& right) {
        if(left==Number{}||right==Number{})return {};
        context_.tick(1+left.coefficients.size()*right.coefficients.size());
        NmodPolynomial a(prime_),b(prime_),result(prime_);
        write(a,left);
        write(b,right);
        nmod_poly_mulmod(result.value,a.value,b.value,modulus_.value);
        return read(result);
    }

    Number reciprocal(const Number& value) {
        if(value==Number{})throw Error(2,"A coefficient-field denominator vanishes modulo the extension modulus.");
        context_.tick(1+degree()*degree());
        NmodPolynomial a(prime_),result(prime_);
        write(a,value);
        if(!nmod_poly_invmod(result.value,a.value,modulus_.value))
            throw Error(4,"Could not invert a nonzero coefficient in an irreducible finite extension.");
        auto inverse=read(result);
        if(multiply(inverse,value)!=Number{1})
            throw Error(4,"A finite-field inverse failed exact verification.");
        return inverse;
    }

    std::string source(const Number& value) const {
        std::string result;
        for(std::size_t i=0;i<value.coefficients.size();++i) {
            if(value.coefficients[i]==0)continue;
            if(!result.empty())result+="+";
            result+=value.coefficients[i].str();
            if(i>0)result+="*"+generator_;
            if(i>1)result+="^"+std::to_string(i);
        }
        return result.empty()?"0":result;
    }

    std::vector<std::pair<std::vector<Number>,unsigned>> factor(const std::vector<Number>& coefficients) {
        const auto length=coefficients.size();
        if(length<=1)return {};
        context_.tick(1+degree()*length*length*length);
        NativeFiniteFactors native(modulus_.value);
        NmodPolynomial value(prime_);
        for(std::size_t i=0;i<length;++i) {
            nmod_poly_zero(value.value);
            write(value,coefficients[i]);
            fq_nmod_set_nmod_poly(native.coefficient,value.value,native.context);
            fq_nmod_poly_set_coeff(native.polynomial,static_cast<slong>(i),native.coefficient,native.context);
        }
        fq_nmod_poly_factor(native.factors,native.coefficient,native.polynomial,native.context);
        fq_nmod_get_nmod_poly(value.value,native.coefficient,native.context);
        if(read(value)!=coefficients.back())
            throw Error(4,"Finite-field factorization did not retain its leading coefficient.");
        std::vector<std::pair<std::vector<Number>,unsigned>> output;
        for(slong i=0;i<native.factors->num;++i) {
            context_.tick(1+length*length);
            const auto* factor=native.factors->poly+i;
            const auto count=fq_nmod_poly_length(factor,native.context);
            if(count<2||native.factors->exp[i]<1||native.factors->exp[i]>=static_cast<slong>(length)||
               !fq_nmod_poly_is_irreducible(factor,native.context))
                throw Error(4,"A finite-extension factor failed irreducibility or degree checks.");
            std::vector<Number> entries;
            for(slong j=0;j<count;++j) {
                fq_nmod_poly_get_coeff(native.coefficient,factor,j,native.context);
                fq_nmod_get_nmod_poly(value.value,native.coefficient,native.context);
                entries.push_back(read(value));
            }
            if(entries.back()!=Number{1})
                throw Error(4,"A finite-extension factor was not monic.");
            output.emplace_back(std::move(entries),static_cast<unsigned>(native.factors->exp[i]));
        }
        return output;
    }

    Json metadata() const {
        auto modulus=Json::array();
        for(const auto& entry:defining_)modulus.push_back(entry.str());
        return {{"coefficient_domain","GF(p)[a]/(f)"},{"prime",prime_},{"generator",generator_},
                {"field_degree",degree()},{"modulus",std::move(modulus)},
                {"irreducibility","flint_prime_field_irreducibility"}};
    }

private:
    std::int64_t reduce(const Rational& value) const {
        const auto canonical=[&](const Integer& integer) {
            auto remainder=static_cast<std::int64_t>((integer%prime_).convert_to<std::int64_t>());
            return remainder<0?remainder+prime_:remainder;
        };
        const auto numeratorValue=canonical(numerator(value));
        const auto denominatorValue=canonical(denominator(value));
        if(denominatorValue==0)throw Error(2,"A rational coefficient denominator vanishes in the selected characteristic.");
        return denominatorValue==1?numeratorValue:
            field_.multiply(numeratorValue,field_.reciprocal(denominatorValue));
    }

    void write(NmodPolynomial& target,const Number& value) const {
        for(std::size_t i=0;i<value.coefficients.size();++i)
            nmod_poly_set_coeff_ui(target.value,static_cast<slong>(i),
                                   static_cast<ulong>(reduce(value.coefficients[i])));
    }

    Number read(const NmodPolynomial& value) const {
        Polynomial coefficients(static_cast<std::size_t>(nmod_poly_length(value.value)));
        for(std::size_t i=0;i<coefficients.size();++i)
            coefficients[i]=nmod_poly_get_coeff_ui(value.value,static_cast<slong>(i));
        return Number{std::move(coefficients)};
    }

    ScalarContext& context_;
    std::int64_t prime_;
    modular_matrix::PrimeField field_;
    NmodPolynomial modulus_;
    std::string generator_;
    Polynomial defining_;
};

class AlgebraicCoefficients {
public:
    explicit AlgebraicCoefficients(Field& field):field_(field) {}
    std::int64_t characteristic() const { return 0; }
    std::size_t degree() const { return field_.degree(); }
    Number coefficientValue(const Json& graph) {return field_.read(graph);}
    Number add(const Number& a,const Number& b) {return field_.add(a,b);}
    Number negate(const Number& a) {return field_.negate(a);}
    Number multiply(const Number& a,const Number& b) {return field_.multiply(a,b);}
    Number reciprocal(const Number& a) {return field_.reciprocal(a);}
    std::string source(const Number& a) {return field_.source(a);}
    Json metadata() const {return field_.metadata();}
    int sign(const Number& a) {return field_.realSign(a);}

private:
    Field& field_;
};

using Poly=std::map<Monomial,Number,MonomialOrder>;
struct Division {
    std::vector<Poly> quotients;
    Poly remainder;
};

template<class Coefficients>
class Ring {
public:
    Ring(ScalarContext& scalar,Coefficients& field,Order order,const std::string& generator,
         std::vector<std::string> variables)
        : context(scalar),field_(field),order_(order),variables_(std::move(variables)),generator_(generator) {
        const std::set<std::string> unique(variables_.begin(),variables_.end());
        if(unique.size()!=variables_.size()||unique.contains(generator_)||variables_.empty()||variables_.size()>8)
            throw Error(1,"Use distinct polynomial variables different from the field generator.");
        for(const auto& name:variables_)context.variable(name);
    }

    ScalarContext& context;

    Poly zero() const {return Poly{MonomialOrder{order_}};}
    Poly constant(const Number& number) {
        auto result=zero();
        put(result,{},number);
        return result;
    }

    Poly variable(std::size_t index) {
        auto result=zero();
        Monomial monomial{};
        monomial[index]=1;
        put(result,monomial,Number{1});
        return result;
    }

    Number one() const {return Number{1};}
    Number reciprocal(const Number& value) {return field_.reciprocal(value);}
    Number negate(const Number& value) {return field_.negate(value);}
    Number product(const Number& left,const Number& right) {return field_.multiply(left,right);}

    void addScaled(Poly& out,const Poly& input,const Monomial& factor,const Number& scale) {
        if(scale==Number{})return;
        for(const auto& [monomial,coefficient]:input)
            put(out,productMonomial(monomial,factor),field_.multiply(scale,coefficient));
    }

    void addScaled(Poly& out,const Poly& input,const Monomial& factor,int sign) {
        if(sign!=1&&sign!=-1)throw Error(4,"Unexpected integral polynomial certificate scale.");
        for(const auto& [monomial,coefficient]:input)
            put(out,productMonomial(monomial,factor),sign==1?coefficient:field_.negate(coefficient));
    }

    Poly multiply(const Poly& left,const Poly& right) {
        auto result=zero();
        for(const auto& [monomial,coefficient]:left)addScaled(result,right,monomial,coefficient);
        return result;
    }

    Poly power(Poly value,unsigned exponent) {
        auto result=constant(one());
        for(;exponent;exponent/=2) {
            if(exponent%2)result=multiply(result,value);
            if(exponent>1)value=multiply(value,value);
        }
        return result;
    }

    Number scalarPower(Number value,std::uint64_t exponent) {
        auto result=one();
        for(;exponent;exponent/=2) {
            context.tick();
            if(exponent%2)result=field_.multiply(result,value);
            if(exponent>1)value=field_.multiply(value,value);
        }
        return result;
    }

    Poly monic(const Poly& polynomial) {
        if(polynomial.empty()||polynomial.rbegin()->second==one())return polynomial;
        auto result=zero();
        addScaled(result,polynomial,{},reciprocal(polynomial.rbegin()->second));
        return result;
    }

    Division divide(Poly dividend,const std::vector<Poly>& divisors) {
        Division result{std::vector<Poly>(divisors.size(),zero()),zero()};
        std::vector<Number> leading;
        leading.reserve(divisors.size());
        for(const auto& divisor:divisors) {
            if(divisor.empty())throw Error(4,"A polynomial division used an empty divisor.");
            const auto& coefficient=divisor.rbegin()->second;
            leading.push_back(coefficient==one()?one():reciprocal(coefficient));
        }
        while(!dividend.empty()) {
            context.tick(1+divisors.size());
            const auto [term,value]=*dividend.rbegin();
            const auto divisor=std::find_if(divisors.begin(),divisors.end(),[&](const Poly& poly) {
                return divides(poly.rbegin()->first,term);
            });
            if(divisor==divisors.end()) {
                dividend.erase(term);
                put(result.remainder,term,value);
                continue;
            }
            const auto index=static_cast<std::size_t>(divisor-divisors.begin());
            const auto monomial=quotientMonomial(term,divisor->rbegin()->first);
            const auto factor=field_.multiply(value,leading[index]);
            put(result.quotients[index],monomial,factor);
            addScaled(dividend,*divisor,monomial,field_.negate(factor));
        }
        return result;
    }

    Poly exactQuotient(const Poly& polynomial,const Poly& factor) {
        auto result=divide(polynomial,{factor});
        if(!result.remainder.empty())throw Error(4,"A verified polynomial factor did not divide exactly.");
        verifyCombination(*this,polynomial,zero(),{factor},result.quotients);
        return std::move(result.quotients.front());
    }

    Poly gcd(Poly left,Poly right) {
        while(!right.empty()) {
            auto tail=divide(std::move(left),{right}).remainder;
            left=std::move(right);
            right=std::move(tail);
        }
        return monic(left);
    }

    Poly derivative(const Poly& polynomial) {
        auto result=zero();
        for(const auto& [monomial,coefficient]:polynomial) {
            if(monomial[0]==0)continue;
            auto term=monomial;
            --term[0];
            const auto exponent=field_.coefficientValue({{"kind","rational"},
                {"numerator",std::to_string(monomial[0])},{"denominator","1"}});
            put(result,term,field_.multiply(coefficient,exponent));
        }
        return result;
    }

    std::int64_t characteristic() const {return field_.characteristic();}

    std::vector<std::pair<Poly,unsigned>> irreducibleFactors(const Poly& input) {
        if constexpr(requires(std::vector<Number> coefficients) {field_.factor(coefficients);}) {
            std::vector<Number> coefficients(degree(input.rbegin()->first)+1);
            for(const auto& [term,value]:input)coefficients[term[0]]=value;
            auto raw=field_.factor(coefficients);
            std::vector<std::pair<Poly,unsigned>> factors;
            for(const auto& [entries,multiplicity]:raw) {
                auto factor=zero();
                for(std::size_t i=0;i<entries.size();++i) {
                    Monomial term{};
                    term[0]=static_cast<std::uint8_t>(i);
                    put(factor,term,entries[i]);
                }
                factors.emplace_back(std::move(factor),multiplicity);
            }
            return factors;
        } else throw Error(1,"Irreducible factorization in this route requires a finite extension.");
    }

    Poly frobeniusRoot(const Poly& input) {
        if(characteristic()==0)throw Error(4,"Inseparability requires positive characteristic.");
        const auto prime=static_cast<unsigned>(characteristic());
        auto result=zero();
        for(const auto& [monomial,coefficient]:input) {
            if(monomial[0]%prime!=0)throw Error(4,"An inseparable polynomial failed the p-th power test.");
            auto term=monomial;
            term[0]=static_cast<std::uint8_t>(term[0]/prime);
            auto root=coefficient;
            for(std::size_t i=1;i<field_.degree();++i)root=scalarPower(std::move(root),prime);
            if(scalarPower(root,prime)!=coefficient)
                throw Error(4,"An inverse Frobenius coefficient failed exact verification.");
            put(result,term,root);
        }
        return result;
    }

    Poly read(const Json& entry) {
        const auto expression=entry.is_string()?context.parse(entry.get_ref<const std::string&>()):
            entry.is_number_integer()?context.rational(entry.dump()):
            throw Error(1,"Supply exact polynomial source or integer data.");
        auto result=fromGraph(expressionGraph(context,expression));
        if(result.size()>256||(!result.empty()&&std::ranges::any_of(result,[](const auto& term){
            return degree(term.first)>32;
        })))throw Error(7,"Input polynomials are bounded to 256 terms and total degree 32.");
        return result;
    }

    std::vector<Poly> entries(const Json& array,std::size_t maximum) {
        if(!array.is_array()||array.empty()||array.size()>maximum)
            throw Error(1,"The polynomial vector has an unsupported number of entries.");
        std::vector<Poly> result;
        result.reserve(array.size());
        for(const auto& entry:array)result.push_back(read(entry));
        return result;
    }

    Json verifyConditions() {
        if(context.approximate())throw Error(1,"Coefficient-field polynomials require exact inputs.");
        Json checked=Json::array();
        const auto conditions=context.conditions();
        for(const auto& condition:conditions) {
            const auto value=fromGraph(expressionGraph(context,condition.expression));
            if(!isConstant(value))
                throw Error(1,"Polynomial ideals cannot discard a variable-dependent denominator or guard.");
            const auto coefficient=constantValue(value);
            bool allowed=false;
            if(condition.relation=="nonzero")allowed=coefficient!=Number{};
            else if constexpr(requires { field_.sign(coefficient); }) {
                const auto sign=field_.sign(coefficient);
                if(condition.relation=="positive"||condition.relation=="branch")allowed=sign>0;
                else if(condition.relation=="nonnegative")allowed=sign>=0;
                else throw Error(1,"Unknown polynomial condition.");
            } else throw Error(1,"Prime-field extension ideals do not have ordered coefficients.");
            if(!allowed)throw Error(2,"An original coefficient condition fails in the selected field.");
            checked.push_back({{"relation",condition.relation},{"expression",context.source(condition.expression)}});
        }
        return checked;
    }

    std::string source(const Poly& polynomial) {
        std::string out;
        for(const auto& [monomial,coefficient]:polynomial) {
            if(!out.empty())out+="+";
            out+="("+field_.source(coefficient)+")";
            for(std::size_t axis=0;axis<variables_.size();++axis) {
                if(monomial[axis]==0)continue;
                out+="*"+variables_[axis];
                if(monomial[axis]>1)out+="^"+std::to_string(monomial[axis]);
            }
            if(out.size()>maximumReportBytes-reportedBytes_)
                throw Error(7,"The polynomial field certificate exceeds 4 MiB.");
        }
        if(out.empty())out="0";
        if(out.size()>maximumReportBytes-reportedBytes_)
            throw Error(7,"The polynomial field certificate exceeds 4 MiB.");
        reportedBytes_+=out.size();
        return out;
    }

    Json sources(const std::vector<Poly>& entries) {
        auto output=Json::array();
        for(const auto& polynomial:entries)output.push_back(source(polynomial));
        return output;
    }

    static bool isConstant(const Poly& polynomial) {
        return polynomial.empty()||(polynomial.size()==1&&polynomial.begin()->first==Monomial{});
    }

private:
    Number constantValue(const Poly& polynomial) {
        return polynomial.empty()?Number{}:polynomial.begin()->second;
    }

    void put(Poly& output,const Monomial& monomial,const Number& value) {
        context.tick();
        if(value==Number{})return;
        auto [at,inserted]=output.try_emplace(monomial,value);
        if(!inserted) {
            at->second=field_.add(at->second,value);
            if(at->second==Number{})output.erase(at);
        }
        if(output.size()>1024)throw Error(7,"A coefficient-field polynomial exceeded 1024 intermediate terms.");
    }

    Poly fromGraph(const Json& graph) {
        context.tick();
        const auto& kind=graph.at("kind");
        if(kind=="rational")return constant(field_.coefficientValue(graph));
        if(kind=="symbol") {
            const auto id=graph.at("id").get<std::string>();
            if(id==generator_)return constant(field_.coefficientValue(graph));
            const auto at=std::find(variables_.begin(),variables_.end(),id);
            if(at==variables_.end())throw Error(1,"An undeclared symbol appeared in a coefficient-field polynomial.");
            return variable(static_cast<std::size_t>(at-variables_.begin()));
        }
        if(kind!="call")throw Error(1,"Unsupported input in an exact coefficient-field polynomial.");
        const auto& name=graph.at("name");
        const auto& args=graph.at("args");
        if(name=="add") {
            auto result=zero();
            for(const auto& arg:args)addScaled(result,fromGraph(arg),{},1);
            return result;
        }
        if(name=="mul") {
            auto result=constant(one());
            for(const auto& arg:args)result=multiply(result,fromGraph(arg));
            return result;
        }
        if(name=="pow"&&args.size()==2) {
            const auto exponent=rationalNode(args[1]);
            if(denominator(exponent)!=1||abs(exponent)>128)
                throw Error(1,"Polynomial powers require an exact integer exponent from -128 to 128.");
            auto base=fromGraph(args[0]);
            auto count=exponent.convert_to<int>();
            if(count<0) {
                if(!isConstant(base))throw Error(1,"A polynomial cannot invert an indeterminate expression.");
                base=constant(reciprocal(constantValue(base)));
                count=-count;
            }
            return power(std::move(base),static_cast<unsigned>(count));
        }
        throw Error(1,"Unsupported function in an exact coefficient-field polynomial.");
    }

    Coefficients& field_;
    Order order_;
    std::vector<std::string> variables_;
    std::string generator_;
    std::size_t reportedBytes_=0;
};

} // namespace polynomial_field
