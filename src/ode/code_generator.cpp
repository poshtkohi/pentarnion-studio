#include "native_internal.hpp"
#include "ode/native_build_config.hpp"
#include "native_functions/universal_codegen.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>

namespace penta::ode::detail {
namespace {
constexpr std::string_view nativeHelperMarker="// penta-helper ";

class NativeSupportCatalogue {
    struct Fragment { std::string_view name, text; };
    std::vector<Fragment> fragments_;
    std::map<std::string_view,std::vector<std::string_view>> dependencies_;

    static std::string_view nextWord(std::string_view& words) {
        const auto start=words.find_first_not_of(" \t\r");
        if (start==std::string_view::npos) return {};
        words.remove_prefix(start);
        const auto word=words.substr(0,words.find_first_of(" \t\r"));
        words.remove_prefix(word.size());
        return word;
    }

public:
    explicit NativeSupportCatalogue(std::string_view source) {
        if (source.empty() || source.size()>1024*1024)
            throw OdeError("O1002","Invalid embedded native ODE support source.");

        std::size_t start=0;
        std::string_view name;
        for (std::size_t line=0;line<source.size();) {
            const auto end=std::min(source.find('\n',line),source.size());
            const auto next=end<source.size() ? end+1 : end;
            auto entry=source.substr(line,end-line);
            if (entry.starts_with(nativeHelperMarker)) {
                fragments_.push_back({name,source.substr(start,line-start)});
                entry.remove_prefix(nativeHelperMarker.size());
                name=nextWord(entry);
                if (name.empty()) throw OdeError("O1002","Native helper marker has no name.");
                auto& required=dependencies_[name];
                for (auto need=nextWord(entry); !need.empty(); need=nextWord(entry)) required.push_back(need);
                start=next;
            }
            line=next;
        }
        fragments_.push_back({name,source.substr(start)});
    }

    [[nodiscard]] std::string select(const NativeSupportHelpers& roots,
        const NativeSupportHelpers& provided={}) const {
        std::set<std::string_view> selected;
        std::vector<std::string_view> pending(roots.begin(),roots.end());
        if (dependencies_.contains("always")) pending.emplace_back("always");
        while (!pending.empty()) {
            const auto name=pending.back();
            pending.pop_back();
            if (provided.contains(name) || !selected.insert(name).second) continue;
            const auto found=dependencies_.find(name);
            if (found==dependencies_.end())
                throw OdeError("O1002","Unknown native ODE support helper: "+std::string(name)+".");
            pending.insert(pending.end(),found->second.begin(),found->second.end());
        }
        std::string output;
        for (const auto& fragment : fragments_)
            if (fragment.name.empty() || selected.contains(fragment.name)) output+=fragment.text;
        return output;
    }

};

using language::Type;using language::Expr;using language::ExprKind;
bool scalar(Type t){return t==Type::Real||t==Type::Integer;}
std::size_t width(Type t){if(t==Type::Real)return 1;if(t==Type::Pentarnion)return 5;throw OdeError("O1001","ODE variables must have real or pentarnion type.");}
struct Binding {Type type;std::string code;};
class Generator {
    const language::OdeDefinition& definition;
    std::map<std::string,Binding> bindings;
    std::size_t nodes=0;
    NativeSupportHelpers helpers{"dual", "binary64"};
public:
    Generated result;
    explicit Generator(const language::OdeDefinition&d):definition(d){}
    [[noreturn]] void invalid(const Expr&e,const std::string&m){throw OdeError("O1001",m,e.span);}
    std::string promoted(const Expr&e,std::string code){
        if (e.type==Type::Pentarnion) return code;
        helpers.insert("pent_lift");
        return "lift<S>("+code+")";
    }
    unsigned literal(const language::ExprPtr&e,unsigned maximum){
        unsigned n=0;if(!e||e->kind!=ExprKind::IntegerLiteral)throw OdeError("O1001","Native ODE power/coeff needs a nonnegative integer literal.",e?e->span:language::SourceSpan{});
        const auto parsed=std::from_chars(e->text.data(),e->text.data()+e->text.size(),n);
        if(parsed.ec!=std::errc{}||parsed.ptr!=e->text.data()+e->text.size()||n>maximum)invalid(*e,"Native ODE literal index/exponent is outside its supported range.");
        return n;
    }
    std::string expression(const language::ExprPtr&ptr,std::size_t depth=0){
        if(!ptr)throw OdeError("O1001","Missing ODE derivative expression.");
        const Expr&e=*ptr;
        if(++nodes>20000||depth>128)invalid(e,"Native ODE expression exceeds the node/depth limit.");
        if(!scalar(e.type)&&e.type!=Type::Pentarnion)invalid(e,"Unsupported native ODE expression type.");
        result.normalized+=std::to_string(static_cast<int>(e.kind))+":"+std::to_string(static_cast<int>(e.type))+":"+std::to_string(e.text.size())+":"+e.text+"[";
        auto child=[&](std::size_t i){if(i>=e.children.size())invalid(e,"Malformed ODE expression.");return expression(e.children[i],depth+1);};
        auto arity=[&](std::size_t n){if(e.children.size()!=n)invalid(e,"Malformed ODE expression arity.");};
        std::string code;
        switch(e.kind){
        case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:{
            arity(0);double number=0;const auto parsed=std::from_chars(e.text.data(),e.text.data()+e.text.size(),number,std::chars_format::general);
            if(parsed.ec!=std::errc{}||parsed.ptr!=e.text.data()+e.text.size()||!std::isfinite(number))invalid(e,"ODE numeric literal must be finite binary64.");
            std::ostringstream out;out.imbue(std::locale::classic());out<<std::hexfloat<<number;code="S("+out.str()+"L)";break;
        }
        case ExprKind::Reference:{
            arity(0);const auto it=bindings.find(e.text);
            if(it!=bindings.end()){if(it->second.type!=e.type)invalid(e,"ODE reference type does not match its declaration.");code=it->second.code;}
            else {const std::map<std::string,unsigned> bases{{"i",1},{"j",2},{"k",3},{"ell",4}};const auto b=bases.find(e.text);
                if(b==bases.end()||e.type!=Type::Pentarnion)invalid(e,"ODE references must be declared states, parameters or time.");
                helpers.insert("pent_basis");
                code="basis<S>("+std::to_string(b->second)+")";}
            break;
        }
        case ExprKind::Group:arity(1);code="("+child(0)+")";break;
        case ExprKind::Unary:{
            arity(1);
            if (e.text!="+" && e.text!="-") invalid(e,"Unsupported native ODE unary operator.");
            if (e.text=="-") helpers.insert(e.type==Type::Pentarnion ? "pent_negate" : "dual_negate");
            code="("+(e.text=="-"?std::string("-"):std::string{})+child(0)+")";
            break;
        }
        case ExprKind::Binary:{
            arity(2);const std::string a=child(0),b=child(1);
            const auto at=e.children[0]->type,bt=e.children[1]->type;
            const bool pentLeft=at==Type::Pentarnion, pentRight=bt==Type::Pentarnion;
            if(e.text=="+"||e.text=="-") {
                if (e.type==Type::Pentarnion) {
                    helpers.insert(e.text=="+" ? "pent_add" : "pent_subtract");
                    code="("+promoted(*e.children[0],a)+e.text+promoted(*e.children[1],b)+")";
                } else {
                    helpers.insert(e.text=="+" ? "dual_add" : "dual_subtract");
                    code="("+a+e.text+b+")";
                }
            } else if(e.text=="*") {
                if (pentLeft && pentRight) {
                    helpers.insert("pent_product");
                    code="product("+a+","+b+",gamma)";
                } else {
                    helpers.insert(pentLeft ? "pent_scale" : pentRight ? "pent_left_scale" : "dual_multiply");
                    code="("+a+"*"+b+")";
                }
            } else if(e.text=="/") {
                if (!scalar(bt)) invalid(e,"Native ODE division requires a real scalar denominator.");
                helpers.insert(pentLeft ? "pent_divide" : "scalar_divide");
                code="divide("+a+","+b+")";
            } else if(e.text=="^") {
                const auto exponent=std::to_string(literal(e.children[1],64));
                helpers.insert(pentLeft ? "pent_power" : "integer_power");
                code=pentLeft ? "power("+a+","+exponent+",gamma)" : "integerPower("+a+","+exponent+")";
            } else invalid(e,"Unsupported native ODE binary operator.");
            break;
        }
        case ExprKind::PentConstructor:case ExprKind::Call:{
            const std::string name=e.kind==ExprKind::PentConstructor?"pent":e.text;
            if(name=="pent"){
                helpers.insert("pent_make");arity(5);code="pent<S>(";for(unsigned i=0;i<5;++i){if(!scalar(e.children[i]->type))invalid(e,"pent constructor coefficients must be real.");if(i)code+=",";code+=child(i);}code+=")";
            }else if(name=="sin"||name=="cos"||name=="tan"||name=="exp"||name=="log"||name=="sqrt"||name=="sinh"||name=="cosh"||name=="tanh"){
                arity(1);
                if (!scalar(e.children[0]->type)) invalid(e,"Native ODE elementary functions currently require real arguments.");
                const auto helper="math_"+name;
                helpers.insert(helper);
                code=helper+"("+child(0)+")";
            }else if(name=="conj"||name=="scalar"||name=="pure"||name=="norm2"){
                arity(1);const auto a=promoted(*e.children[0],child(0));
                if (name=="scalar") code="("+a+").c[0]";
                else {
                    const auto helper=name=="conj" ? "conjugate" : name;
                    helpers.insert(helper);
                    code=helper+"("+a+")";
                }
            }else if(name=="coeff"){
                arity(2);code="("+promoted(*e.children[0],child(0))+").c["+std::to_string(literal(e.children[1],4))+"]";
                // Record the literal in the normalized tree too.
                (void)child(1);
            }else if(name=="commutator"||name=="associator"){
                arity(name=="commutator"?2:3);helpers.insert(name);code=name+"(";
                for(std::size_t i=0;i<e.children.size();++i){if(i)code+=",";code+=promoted(*e.children[i],child(i));}code+=",gamma)";
            }else invalid(e,"Unsupported function in native ODE: "+name+".");
            break;
        }
        default:invalid(e,"Unsupported expression in native ODE.");
        }
        result.normalized+="]";return code;
    }
    Generated run(){
        if(definition.states.empty()||definition.states.size()>64||definition.parameters.size()>128||definition.derivatives.size()!=definition.states.size())throw OdeError("O1001","ODE must have 1..64 states and exactly one derivative per state.",definition.span);
        auto add=[&](const language::OdeVariable&v,const std::string&code){if(v.name.empty()||bindings.contains(v.name)||v.name=="i"||v.name=="j"||v.name=="k"||v.name=="ell")throw OdeError("O1001","Duplicate or reserved ODE variable name.",v.span);bindings.emplace(v.name,Binding{v.type,code});};
        if(definition.timeName.empty())throw OdeError("O1001","ODE requires an explicit time variable.",definition.span);
        bindings.emplace(definition.timeName,Binding{Type::Real,"S(time)"});
        std::string setup;
        auto variables=[&](const std::vector<language::OdeVariable>&vars,bool state){
            std::size_t offset=0,index=0;
            for(const auto&v:vars){const auto n=width(v.type);const std::string name=(state?"s":"p")+std::to_string(index++);add(v,name);
                if(n==1)setup+="const S "+name+"="+(state?"y":"parameters")+"["+std::to_string(offset)+"];\n";
                else {helpers.insert("pent_make");setup+="const Pent<S> "+name+"=pent<S>(";for(std::size_t c=0;c<5;++c){if(c)setup+=",";setup+=(state?"y":"parameters")+std::string("[")+std::to_string(offset+c)+"]";}setup+=");\n";}
                result.normalized+=(state?"state:":"parameter:")+std::to_string(v.name.size())+":"+v.name+":"+std::to_string(static_cast<int>(v.type))+";";offset+=n;
            }return offset;
        };
        result.coordinates=variables(definition.states,true);result.parameters=variables(definition.parameters,false);
        if(result.coordinates>64||result.parameters>128)throw OdeError("O1001","Native ODE supports at most 64 state and 128 parameter coordinates.",definition.span);
        std::string body=setup;std::size_t offset=0;
        for(std::size_t i=0;i<definition.derivatives.size();++i){const auto&e=definition.derivatives[i];std::string code=expression(e);
            const auto n=width(definition.states[i].type);
            if(n==1){if(!scalar(e->type))invalid(*e,"Real-state derivative must be real.");body+="out["+std::to_string(offset)+"]="+code+";\n";}
            else{code=promoted(*e,code);body+="const auto derivative"+std::to_string(i)+"="+code+";\n";for(std::size_t c=0;c<5;++c)body+="out["+std::to_string(offset+c)+"]=derivative"+std::to_string(i)+".c["+std::to_string(c)+"];\n";}
            offset+=n;
        }
#ifdef PENTA_DISTRIBUTION_BUILD
        const std::string header(embeddedNativeSupport);
#else
        static const NativeSupportCatalogue nativeSupport(embeddedSelectableNativeSupport);
        const auto header=nativeSupport.select(helpers);
#endif
        const std::string dimension=std::to_string(result.coordinates),parameters=std::to_string(result.parameters);
        result.source=header+"\nusing namespace penta_generated;\nconstexpr std::size_t N="+dimension+", P="+parameters+";\n"
            "template<class S>void model(double time,double gamma,const S*y,const S*parameters,S*out){\n"+body+"}\n"
            "#ifdef _WIN32\n#define MODEL_EXPORT extern \"C\" __declspec(dllexport)\n#else\n#define MODEL_EXPORT extern \"C\" __attribute__((visibility(\"default\")))\n#endif\n"
            "MODEL_EXPORT unsigned penta_model_abi(){return 1;}\nMODEL_EXPORT unsigned penta_model_coordinates(){return N;}\nMODEL_EXPORT unsigned penta_model_parameters(){return P;}\n"
            "MODEL_EXPORT int penta_model_evaluate(double t,double g,const double*y,const double*p,double*out,double*jac,char*error,std::size_t capacity){try{"
            "if(jac){std::array<Dual<N>,N>a{},r{};std::array<Dual<N>,P>b{};for(std::size_t i=0;i<N;++i){a[i]=Dual<N>(y[i]);a[i].d[i]=1;a[i].stateDependent=true;}for(std::size_t i=0;i<P;++i)b[i]=Dual<N>(p[i]);model(t,g,a.data(),b.data(),r.data());for(std::size_t i=0;i<N;++i){out[i]=binary64(r[i].v);for(std::size_t j=0;j<N;++j)jac[i*N+j]=binary64(r[i].d[j]);}}"
            "else{std::array<long double,N>a{},r{};std::array<long double,P>b{};for(std::size_t i=0;i<N;++i)a[i]=y[i];for(std::size_t i=0;i<P;++i)b[i]=p[i];model(t,g,a.data(),b.data(),r.data());for(std::size_t i=0;i<N;++i)out[i]=binary64(r[i]);}return 0;}catch(const std::domain_error&e){if(error&&capacity){std::strncpy(error,e.what(),capacity-1);error[capacity-1]=0;}return -2;}catch(const std::exception&e){if(error&&capacity){std::strncpy(error,e.what(),capacity-1);error[capacity-1]=0;}return -1;}catch(...){if(error&&capacity){std::strncpy(error,\"Unknown native ODE evaluation error.\",capacity-1);error[capacity-1]=0;}return -1;}}\n";
        return std::move(result);
    }
};
}
std::string selectNativeSupport(std::string_view source,const NativeSupportHelpers& roots,
    const NativeSupportHelpers& provided) {
    return NativeSupportCatalogue(source).select(roots,provided);
}
std::string fullNativeSupport(std::string_view source) {
    // Callback keys continue to use the source with selector comments removed.
    std::string output;
    output.reserve(source.size());
    std::size_t start=0;
    for (auto marker=source.find(nativeHelperMarker);marker!=std::string_view::npos;
         marker=source.find(nativeHelperMarker,marker+nativeHelperMarker.size())) {
        if (marker!=0 && source[marker-1]!='\n') continue;
        output+=source.substr(start,marker-start);
        const auto end=source.find('\n',marker);
        if (end==std::string_view::npos) return output;
        start=end+1;
    }
    output+=source.substr(start);
    return output;
}
Generated generate(const language::OdeDefinition&d){if(native_functions::usesUniversalCoordinates(d))return native_functions::detail::generateUniversalOde(d);return Generator(d).run();}
} // namespace penta::ode::detail
