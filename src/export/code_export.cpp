#include "code_export.hpp"
#include "export_licence_text.hpp"
#include "language/pde_flux_signature.hpp"
#include <algorithm>
#include <iomanip>
#include <functional>
#include <limits>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
namespace penta::exporting {
namespace {
using namespace language;
const char* pythonPortableSolvers =
#include "python_portable_solvers.inc"
;
const char* matlabPortableSolvers =
#include "matlab_portable_solvers.inc"
;
const char* pythonGeneric=
#include "python_generic.inc"
;
const char* matlabGeneric=
#include "matlab_generic.inc"
;
const char* pythonRepro=
#include "python_repro.inc"
;
const char* matlabRepro=
#include "matlab_repro.inc"
;
const char* pythonFlux =
#include "portable/python_flux.inc"
;
const char* matlabFlux =
#include "portable/matlab_flux.inc"
;
#ifndef PENTA_DISTRIBUTION_BUILD
const char* pythonRuntime=
#include "python_runtime.inc"
#include "python_scientific.inc"
#include "python_optimize.inc"
#include "python_graph.inc"
#include "python_pde.inc"
#include "python_geometry.inc"
#include "python_mechanics.inc"
#include "python_advanced_ode.inc"
#include "python_hybrid.inc"
#include "python_reverse.inc"
;
const char* matlabRuntime=
#include "matlab_runtime.inc"
#include "matlab_scientific.inc"
#include "matlab_optimize.inc"
#include "matlab_graph.inc"
#include "matlab_pde.inc"
#include "matlab_geometry.inc"
#include "matlab_mechanics.inc"
#include "matlab_advanced_ode.inc"
#include "matlab_hybrid.inc"
#include "matlab_reverse.inc"
;
const char* matlabDual=
#include "matlab_dual.inc"
;
#endif
std::string quote(std::string_view text){std::string out="\"";for(unsigned char c:text){if(c=='\\'||c=='\"'){out+='\\';out+=char(c);}else if(c=='\n')out+="\\n";else if(c=='\r')out+="\\r";else if(c=='\t')out+="\\t";else if(c<32){std::ostringstream hex;hex<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<unsigned(c);out+=hex.str();}else out+=char(c);}return out+'"';}
std::string identifier(std::string_view name){std::string out="u_";for(unsigned char c:name){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9'))out+=char(c);else{std::ostringstream hex;hex<<"_x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c)<<'_';out+=hex.str();}}return out;}
bool matrix(Type type){return type==Type::RealMatrix||type==Type::PentarnionMatrix||type==Type::LogicalMatrix||type==Type::RealSeries||type==Type::PentarnionSeries||type==Type::IntegerRange||type==Type::RealRange;}
struct Unsupported {std::string text;SourceSpan span;};
struct Function {std::shared_ptr<const FunctionDefinition> definition;std::string source,name;};
struct Model {std::shared_ptr<const OdeDefinition> definition;std::string source,name;};
class Emitter {
    Target target_;Options options_;Result result_;std::ostringstream stream_;std::size_t line_=1,temporary_=0;int depth_=0;std::string source_;
    std::vector<Function> functions_;std::vector<Model> models_;std::set<const Program*> imports_;std::set<std::string> bound_;
    std::map<std::string,std::string> moduleAliases_;
    std::set<const Statement*> initialResets_;
    bool figures_=false,inModel_=false,scipy_=false,reproduction_=false,explicitOde_=false;const FunctionDefinition* activeFunction_=nullptr;
    bool portableFlux_ = false;
    bool matlabOptimization_ = false;
    bool python() const{return target_==Target::Python;}
    [[noreturn]] void unsupported(std::string text,SourceSpan span) const{throw Unsupported{std::move(text),span};}
    std::string q(std::string_view text) const {
        if(python())return quote(text);
        std::string out="'";for(char c:text){if(c=='\'')out+="''";else if(c=='\n'||c=='\r')unsupported("MATLAB export does not yet support multiline string literals.",{});else out+=c;}return out+'\'';
    }
    std::string list(const std::vector<std::string>& values,bool cells=false) const {std::string out=python()?"[":cells?"{":"[";for(std::size_t n=0;n<values.size();++n){if(n)out+=",";out+=values[n];}return out+(python()?"]":cells?"}":"]");}
    std::string helper(const std::string& name,const std::vector<std::string>& values) {
        if(python()&&(name=="scientific"||name=="graph"||name=="ode"||name=="masssolve"||
           name=="ode_adjoint"||name=="hybrid"||name=="hybrid_adjoint"))scipy_=true;
        if(!python()&&name=="scientific")matlabOptimization_=true;
        std::string out=python()?"p_"+name+"(":"penta_runtime("+q(name);for(std::size_t n=0;n<values.size();++n){if(n||!python())out+=",";out+=values[n];}return out+")";
    }
    std::string boolean(bool value)const{return python()?(value?"True":"False"):(value?"true":"false");}
    std::string call(const std::string& name,const std::vector<std::string>& args){std::vector<std::string> values{q(name)};values.insert(values.end(),args.begin(),args.end());return helper("call",values);}
    void emit(std::string text,SourceSpan span={}){const bool control=text=="end"||text=="else"||text.starts_with("function ")||text.starts_with("for ")||text.starts_with("if ")||text.starts_with("while ")||text.starts_with("%");stream_<<std::string(depth_*4,' ')<<text<<(python()||control?"\n":";\n");result_.sourceMap.push_back({python()?"exported.py":"exported.m",source_,line_,span});line_+=std::count(text.begin(),text.end(),'\n')+1;}
    std::string functionName(const std::shared_ptr<const FunctionDefinition>& function,SourceSpan span)const{for(const auto& entry:functions_)if(entry.definition==function)return entry.name;unsupported("The resolved function is outside the export bundle.",span);}
    std::shared_ptr<const FunctionDefinition> resolvedFunction(const Expr& value)const{
        for(const auto& entry:functions_)if(entry.definition==value.function)return entry.definition;
        std::string name=value.text,source=source_;
        if((value.kind==ExprKind::Invoke&&!value.children.empty())||value.kind==ExprKind::Member){
            const auto& handle=value.kind==ExprKind::Member?value:*value.children[0];name=handle.text;
            if(handle.kind==ExprKind::Member&&handle.children[0]->kind==ExprKind::Reference){const auto found=moduleAliases_.find(source_+"::"+handle.children[0]->text);if(found==moduleAliases_.end())return {};source=found->second;}
            else if(handle.kind!=ExprKind::FunctionHandle)return {};
        }
        for(const auto& entry:functions_)if(entry.source==source&&entry.definition->name==name)return entry.definition;
        return {};
    }
    std::string modelName(const std::shared_ptr<const OdeDefinition>& model,SourceSpan span)const{for(const auto& entry:models_)if(entry.definition==model)return entry.name;unsupported("The resolved ODE model is outside the export bundle.",span);}
#include "generic_export.inc"
    std::string cast(std::string value, Type type, const std::shared_ptr<const ValueSchema>& schema = {},
                     SourceSpan span = {}) {
        if (type == Type::Element || type == Type::ElementMatrix)
            return generic(type == Type::Element ? "cast" : "array",
                           {genericTable(schema, span), std::move(value)});
        if (type == Type::Pentarnion || type == Type::PentarnionMatrix)
            return helper("cast", {std::move(value),q(type==Type::Pentarnion?"pentarnion":"pentarnionmatrix")});
        return value;
    }
    void checkReproductionPath(const Expr& path,std::initializer_list<std::string_view> extensions)const{
        if(path.kind!=ExprKind::StringLiteral)return;
        const auto dot=path.text.find_last_of('.');
        std::string suffix=dot!=std::string::npos?path.text.substr(dot):"";
        for(auto& letter:suffix)if(letter>='A'&&letter<='Z')letter=static_cast<char>(letter-'A'+'a');
        if(std::find(extensions.begin(),extensions.end(),suffix)==extensions.end()||
           path.text.find('\0')!=std::string::npos)
            unsupported("Use a supported file extension for this portable export operation.",path.span);
    }
    std::optional<std::string> reproductionCall(const Expr& value){
        using enum Type;
        const auto realData=[](Type type){return type==Real||type==Integer||type==RealMatrix||
            type==RealSeries||type==RealRange||type==IntegerRange;};
        const auto& name=value.text;
        std::vector<std::string> args;
        if(name=="readmatrix"||name=="csvread"||name=="writematrix"||name=="csvwrite"){
            const bool reading=name=="readmatrix"||name=="csvread";
            const auto pathIndex=name=="writematrix"?1u:0u;
            const auto& path=*value.children[pathIndex];
            checkReproductionPath(path,{".csv"});
            const auto needed=reading?1u:2u;
            const Expr* settings=nullptr;
            if(value.children.size()>needed){
                settings=value.children.back().get();
                if(settings->kind==ExprKind::StringLiteral&&settings->text.empty())settings=nullptr;
                else if(reading||name!="writematrix"||settings->type!=Record)
                    unsupported("Portable tables use numeric CSV. Sheet options and XLSX are unavailable.",settings->span);
                else if(settings->schema&&
                    (settings->schema->fields.size()!=1||settings->schema->fields[0].name!="header"||
                     settings->schema->fields[0].type!=String))
                    unsupported("Portable CSV write options require one header string.",settings->span);
            }
            args.push_back(q(reading?"read_csv":"write_csv"));
            if(!reading){
                const auto& data=value.children[1-pathIndex];
                if(!realData(data->type))unsupported("Portable CSV output requires a real scalar or matrix.",data->span);
                args.push_back(expression(data));
            }
            args.push_back(expression(value.children[pathIndex]));
            if(settings)args.push_back(expression(value.children.back()));
        }else if(name=="exportgraphics"){
            checkReproductionPath(*value.children[0],{".png",".svg",".pdf"});
            if(value.children.size()==2&&value.children[1]->schema){
                static const std::set<std::string> supported{"width_cm","height_cm","dpi","overwrite","layout","create_directory"};
                for(const auto& field:value.children[1]->schema->fields)if(!supported.contains(field.name))
                    unsupported("No portable figure output mapping for option "+field.name+".",value.children[1]->span);
            }
            args.push_back(q(name));
            for(const auto& child:value.children)args.push_back(expression(child));
        }else if(name=="min"||name=="max"||name=="acos"||name=="log10"){
            if(inModel_)unsupported("This portable reference check has no target analytic derivative.",value.span);
            args.push_back(q(name));
            for(const auto& child:value.children){
                if(!realData(child->type))unsupported("Portable reference checks require real scalar or matrix values.",child->span);
                args.push_back(expression(child));
            }
        }else return {};
        reproduction_=true;
        std::string out="penta_repro(";
        for(std::size_t n=0;n<args.size();++n){if(n)out+=",";out+=args[n];}
        return out+")";
    }
    std::string selectors(const std::string& base,const std::vector<ExprPtr>& arguments){std::vector<std::string> values;for(std::size_t n=0;n<arguments.size();++n)values.push_back(expression(arguments[n],base,n,arguments.size()));return list(values,true);}
    void validateAnalyticFunction(const std::shared_ptr<const FunctionDefinition>& definition){
        std::set<const FunctionDefinition*> inspected;std::function<void(const std::shared_ptr<const FunctionDefinition>&)> function;std::function<void(const ExprPtr&)> expr;std::function<void(const std::vector<Statement>&)> statements;
        expr=[&](const ExprPtr&pointer){if(!pointer)return;const auto&node=*pointer;if(node.type==Type::Complex||node.type==Type::Algebra||node.type==Type::Element||node.type==Type::ElementMatrix)unsupported("This target analytic callback adapter requires real/Pentarnion coefficient calculus.",node.span);if(node.kind==ExprKind::Binary&&(node.text=="\\"||((node.text=="/"||node.text=="./")&&(node.children[1]->type==Type::Pentarnion||node.children[1]->type==Type::PentarnionMatrix||(node.text=="/"&&matrix(node.children[1]->type))))))unsupported("Target analytic callbacks do not differentiate ordered/numerical equation-solver calls.",node.span);if(node.kind==ExprKind::Call||node.kind==ExprKind::Invoke){static const std::set<std::string> unavailable{"linsolve","solveleft","solveright","leftop","rightop","inv","det","complex","min","max","acos","log10","readmatrix","csvread","writematrix","csvwrite","exportgraphics"};if(unavailable.contains(node.text))unsupported("No validated target analytic derivative for call "+node.text+".",node.span);if(node.function)function(node.function);else if(node.schema&&node.schema->function)function(node.schema->function);}for(const auto&child:node.children)expr(child);};
        statements=[&](const std::vector<Statement>&body){for(const auto&statement:body){expr(statement.expression);for(const auto&argument:statement.arguments)expr(argument);statements(statement.body);statements(statement.alternative);}};
        function=[&](const std::shared_ptr<const FunctionDefinition>&f){if(!f)return;auto complete=f;for(const auto&entry:functions_)if(entry.definition->name==f->name&&!entry.definition->body.empty()&&(entry.source==source_||(f->origin&&entry.definition->origin&&f->origin->source==entry.definition->origin->source))){complete=entry.definition;break;}if(inspected.insert(complete.get()).second)statements(complete->body);};function(definition);
    }
    std::string scientific(const Expr& value){
        if(!options_.allowScientificAdapters)unsupported("Scientific solver export requires explicit --scientific-adapters opt-in and review of target algorithm mappings.",value.span);
        const bool curve=value.text=="curvefit";const std::size_t required=curve?4:2;if(value.children.size()!=required&&value.children.size()!=required+1)unsupported("Incorrect scientific target adapter argument count.",value.span);
        if(value.children[1]->type!=Type::Real&&value.children[1]->type!=Type::Integer&&value.children[1]->type!=Type::RealMatrix&&value.children[1]->type!=Type::Tuple)unsupported("This target fitting adapter requires an explicitly real initial point or real tuple.",value.children[1]->span);
        const auto& callable=value.children[0];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;if(!function||!function->captureNames.empty())unsupported("Target fitting requires a resolved pure callback without captured values.",callable->span);validateAnalyticFunction(function);std::vector<std::string> names;for(const auto& parameter:function->parameters){if(parameter.type!=Type::Real)unsupported("This target fitting adapter currently binds real scalar parameter groups; algebra/fixed-array unknown ABI mappings are separate.",parameter.span);names.push_back(q(parameter.name));}
        const auto allowedResult=[](Type t,const std::shared_ptr<const ValueSchema>&schema){return t==Type::Real||t==Type::Pentarnion||((t==Type::RealMatrix||t==Type::PentarnionMatrix)&&schema&&!schema->shape.empty());};if(function->results.empty()){if(!allowedResult(function->result,function->resultSchema))unsupported("Target fitting residuals require real/Pentarnion scalars or explicit fixed arrays.",function->span);}else for(std::size_t k=0;k<function->results.size();++k){const auto schema=function->resultSchema&&k<function->resultSchema->elements.size()?function->resultSchema->elements[k].schema:nullptr;if(!allowedResult(function->results[k],schema))unsupported("Target fitting tuple result has no checked coordinate layout.",function->span);}
        static const std::set<std::string> allowed{"parameters","method","loss","loss_scale","jacobian","weights","lower","upper","parameter_scale","max_iterations","max_evaluations","max_wall_seconds","ftol","gtol","xtol","covariance","noise_variance","threads","history_limit","observation_weights","coefficient_weights"};if(value.children.size()>required&&value.children.back()->schema)for(const auto& field:value.children.back()->schema->fields)if(!allowed.contains(field.name)||(!curve&&(field.name=="observation_weights"||field.name=="coefficient_weights")))unsupported("No target fitting mapping for option "+field.name+".",value.children.back()->span);
        std::vector<std::string> args{q(value.text)};for(const auto& child:value.children)args.push_back(expression(child));if(value.children.size()==required)args.push_back(helper("record",{list({},true),list({},true)}));args.push_back(list(names,true));return helper("scientific",args);
    }
    std::string scientificMinimize(const Expr& value){
        if(!options_.allowScientificAdapters)unsupported("Optimization export requires explicit --scientific-adapters opt-in.",value.span);
        if(value.children.size()!=2&&value.children.size()!=3)unsupported("Use minimize(objective,real_initial[,options]).",value.span);
        const auto point=value.children[1];if(point->type!=Type::Integer&&point->type!=Type::Real&&point->type!=Type::RealMatrix&&point->type!=Type::Tuple)unsupported("This target optimization adapter requires an explicitly real initial point.",point->span);
        auto signature=[&](const std::shared_ptr<const FunctionDefinition>& function,bool objective){if(!function||!function->captureNames.empty())unsupported("Target optimization requires resolved pure callback definitions without captures.",value.span);std::vector<std::string> names;for(const auto& parameter:function->parameters){if(parameter.type!=Type::Real)unsupported("This optimization target currently maps real scalar parameter groups.",parameter.span);names.push_back(q(parameter.name));}const auto outputs=function->results.empty()?std::vector<Type>{function->result}:function->results;if(outputs.empty()||!std::all_of(outputs.begin(),outputs.end(),[](Type type){return type==Type::Real;})||(objective&&outputs.size()!=1))unsupported(objective?"A target objective returns one real scalar.":"Target constraints return real scalars or real tuples.",function->span);return list(names,true);};
        const auto& callable=value.children[0];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;std::vector<std::string> metadataNames{q("objective")},metadataValues{signature(function,true)};
        static const std::set<std::string> allowed{"parameters","algorithm","jacobian","lower","upper","parameter_scale","inequality","equality","inequality_parameters","equality_parameters","constraint_tolerance","ftol","ftol_abs","xtol","xtol_abs","max_evaluations","max_wall_seconds","history_limit","initial_step","threads"};
        if(value.children.size()==3){const auto& settings=value.children[2];if(settings->schema)for(const auto&field:settings->schema->fields){if(!allowed.contains(field.name))unsupported("No target optimization mapping for option "+field.name+".",settings->span);if(field.name=="inequality"||field.name=="equality"){metadataNames.push_back(q(field.name));metadataValues.push_back(signature(field.schema?field.schema->function:nullptr,false));}}if(settings->kind==ExprKind::Call&&settings->text=="options")for(std::size_t k=0;k<settings->children.size();++k)if(k<settings->argumentNames.size()&&settings->argumentNames[k]=="algorithm"&&settings->children[k]->kind==ExprKind::StringLiteral){const auto& algorithm=settings->children[k]->text;const std::set<std::string> algorithms=python()?std::set<std::string>{"lbfgs","nelder_mead","slsqp","cobyla","bobyqa","direct"}:std::set<std::string>{"lbfgs","nelder_mead","slsqp"};if(!algorithms.contains(algorithm))unsupported("No explicit target mapping for optimization algorithm "+algorithm+".",settings->children[k]->span);}}
        std::vector<std::string> arguments{q("minimize"),expression(callable),expression(point),value.children.size()==3?expression(value.children[2]):helper("record",{list({},true),list({},true)}),helper("record",{list(metadataNames,true),list(metadataValues,true)})};return helper("scientific",arguments);
    }
    std::string pde(const Expr& value){
        if(!options_.allowScientificAdapters)unsupported("Portable PDE export requires explicit --scientific-adapters opt-in.",value.span);
        if(value.text=="pdecoeff")return helper("pde",{q(value.text),expression(value.children[0]),expression(value.children[1])});
        if(python())scipy_=true;
        const auto& callable=value.children[0];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;
        if(!function||!function->captureNames.empty()||function->parameters.size()<3||(function->result!=Type::Real&&function->result!=Type::Pentarnion)||!function->results.empty())unsupported("PDE target reaction requires a closed real/Pentarnion scalar callback.",callable->span);
        std::vector<std::string> names,kinds;for(std::size_t n=0;n<function->parameters.size();++n){const auto&p=function->parameters[n];if((n==0&&p.type!=function->result)||(n>0&&n<3&&p.type!=Type::Real)||(p.type!=Type::Real&&p.type!=Type::Pentarnion))unsupported("PDE target callback begins(state,real time,real x), then scalar real/Pentarnion parameters.",p.span);names.push_back(q(p.name));kinds.push_back(q(typeName(p.type)));}
        static const std::set<std::string> allowed{"parameters","method","boundary","length","diffusion","t0","t1","time_step","sample_step","left","right","max_steps","max_reaction_evaluations","max_wall_seconds","threads","integrator"};if(value.children.size()==4&&value.children[3]->schema)for(const auto&field:value.children[3]->schema->fields)if(!allowed.contains(field.name))unsupported("No portable PDE target mapping for option "+field.name+".",value.children[3]->span);
        return helper("pde",{q(value.text),expression(callable),expression(value.children[1]),expression(value.children[2]),value.children.size()==4?expression(value.children[3]):helper("record",{list({},true),list({},true)}),list(names,true),list(kinds,true)});
    }
    std::string mechanics(const Expr& value){
        if(!options_.allowScientificAdapters)unsupported("Mechanics target export requires explicit --scientific-adapters opt-in.",value.span);
        const auto& callable=value.children[0];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;
        if(!function||!function->captureNames.empty())unsupported("Target mechanics requires a closed native-compatible callback.",callable->span);
        validateAnalyticFunction(function);
        std::vector<std::string> names;for(const auto&parameter:function->parameters){if(parameter.type!=Type::Real)unsupported("Target Newton coordinates and parameters currently use real scalar groups.",parameter.span);names.push_back(q(parameter.name));}
        if(function->results.empty()){if(function->result!=Type::Real&&!(function->result==Type::RealMatrix&&function->resultSchema&&!function->resultSchema->shape.empty()))unsupported("Target Newton force needs checked real coordinates.",function->span);}else if(!std::all_of(function->results.begin(),function->results.end(),[](Type type){return type==Type::Real;}))unsupported("Target Newton force tuple contains non-real coordinates.",function->span);
        for(std::size_t k=1;k<3;++k)if(value.children[k]->type!=Type::Real&&value.children[k]->type!=Type::Integer&&value.children[k]->type!=Type::RealMatrix)unsupported("Target Newton initial data require real scalars/vectors.",value.children[k]->span);
        static const std::set<std::string> allowed{"form","method","parameters","mass","force_layout","t0","t1","time_step","sample_step","max_wall_seconds","max_steps","max_evaluations","newton_tolerance","regularity_tolerance","max_newton_iterations"};
        if(value.children.size()==4){const auto&settings=value.children[3];if(settings->schema)for(const auto&field:settings->schema->fields)if(!allowed.contains(field.name))unsupported("No portable mechanics target mapping for option "+field.name+".",settings->span);}
        return helper("mechanics",{expression(callable),expression(value.children[1]),expression(value.children[2]),value.children.size()==4?expression(value.children[3]):helper("record",{list({},true),list({},true)}),list(names,true)});
    }
    std::string massSolve(const Expr&value){
        if(!options_.allowScientificAdapters||(python()?!options_.allowPythonBdfAdapter:!options_.allowMatlabOde15sAdapter))unsupported("Regular state/time mass export requires --scientific-adapters and the target BDF adapter opt-in.",value.span);
        std::vector<std::string> metadata;for(unsigned k=0;k<2;++k){const auto&callable=value.children[k];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;if(!function||!function->captureNames.empty())unsupported("Regular mass target callbacks must be closed checked functions.",callable->span);std::vector<std::string> names;for(const auto&p:function->parameters){if(p.type!=Type::Real)unsupported("Regular mass target callbacks currently bind real scalar state/parameter groups.",p.span);names.push_back(q(p.name));}if(k==1&&(function->result!=Type::RealMatrix||!function->resultSchema||function->resultSchema->shape.size()!=2))unsupported("Mass target callback requires an explicit matrix<n,n> result.",callable->span);metadata.push_back(list(names,true));}
        for(unsigned k=2;k<4;++k)if(value.children[k]->type!=Type::Real&&value.children[k]->type!=Type::Integer&&value.children[k]->type!=Type::RealMatrix)unsupported("Regular mass target initial data require real scalar/vector coordinates.",value.children[k]->span);
        static const std::set<std::string> allowed{"parameters","mass_parameters","algebraic","initialization","jacobian","t0","t1","sample_step","rtol","atol","initial_residual_tolerance","index_tolerance","max_wall_seconds","initial_step","maximum_step","max_steps","max_evaluations"};if(value.children[4]->schema)for(const auto&field:value.children[4]->schema->fields)if(!allowed.contains(field.name))unsupported("No regular mass target mapping for option "+field.name+".",value.children[4]->span);
        std::vector<std::string> args;for(const auto&child:value.children)args.push_back(expression(child));args.push_back(helper("record",{list({q("rhs"),q("mass")},true),list(metadata,true)}));return helper("masssolve",args);
    }
    std::string modelMetadata(const OdeDefinition& model,bool indexedReset,SourceSpan span,bool indexedEventCost=false){
        std::vector<std::string> names,widths,parameters,parameterWidths;for(const auto&state:model.states){if(state.type!=Type::Real&&state.type!=Type::Pentarnion)unsupported("Advanced target states require real/Pentarnion scalar groups.",span);names.push_back(q(state.name));widths.push_back(state.type==Type::Real?"1":"5");}for(const auto&p:model.parameters){if(p.type!=Type::Real&&p.type!=Type::Pentarnion)unsupported("Advanced target parameters require real/Pentarnion scalar groups.",span);parameters.push_back(q(p.name));parameterWidths.push_back(p.type==Type::Real?"1":"5");}
        return helper("record",{list({q("states"),q("widths"),q("parameters"),q("parameter_widths"),q("indexed_reset"),q("indexed_event_cost")},true),list({list(names,true),list(widths),list(parameters,true),list(parameterWidths),boolean(indexedReset),boolean(indexedEventCost)},true)});
    }
    bool costSignature(const std::shared_ptr<const FunctionDefinition>& function,const OdeDefinition&model,bool allowIndex,SourceSpan span){
        if(!function||!function->captureNames.empty()||function->result!=Type::Real||function->results.size()>1)unsupported("Target objective/cost requires a closed one-real-result callback.",span);
        std::vector<Type> signature{Type::Real};for(const auto&state:model.states)signature.push_back(state.type);for(const auto&parameter:model.parameters)signature.push_back(parameter.type);const std::size_t skip=allowIndex&&function->parameters.size()==signature.size()+1?1:0;if(function->parameters.size()!=signature.size()+skip||(skip&&function->parameters[0].type!=Type::Real))unsupported("Target cost callback arity/index layout differs from the ODE.",span);for(std::size_t k=0;k<signature.size();++k)if(function->parameters[k+skip].type!=signature[k])unsupported("Target cost callback must match(time,states...,parameters...).",span);validateAnalyticFunction(function);return skip!=0;
    }
    std::string adjoint(const Expr&value){
        if(!options_.allowScientificAdapters||(python()?!options_.allowPythonBdfAdapter:!options_.allowMatlabOde15sAdapter))unsupported("Continuous adjoint export requires --scientific-adapters and target BDF adapter opt-in.",value.span);
        const auto model=value.ode?value.ode:value.children[0]->ode;if(!model)unsupported("Target adjoint requires its resolved ODE model.",value.span);const auto&settings=value.children[2];bool objective=false;static const std::set<std::string> allowed{"parameters","objective","running_cost","t0","t1","sample_step","rtol","atol","method","jacobian","mass","initial_step","max_step","max_seconds"};if(settings->schema)for(const auto&field:settings->schema->fields){if(!allowed.contains(field.name))unsupported("No target continuous-adjoint mapping for option "+field.name+".",settings->span);if(field.name=="objective"||field.name=="running_cost"){costSignature(field.schema?field.schema->function:nullptr,*model,false,settings->span);objective=objective||field.name=="objective";}}if(!objective)unsupported("Target adjoint requires an explicitly checked objective option.",settings->span);
        return helper("ode_adjoint",{(python()?"":"@")+modelName(model,value.span),expression(value.children[1]),expression(settings),modelMetadata(*model,false,value.span)});
    }
    std::string hybrid(const Expr&value){
        if(value.text=="hybridval"){std::vector<std::string> args;for(const auto&child:value.children)args.push_back(expression(child));return helper("hybridval",args);}
        const bool reverse=value.text=="hybridadjoint";const std::size_t initialIndex=reverse?4:3,settingsIndex=initialIndex+1;
        if(!options_.allowScientificAdapters||(python()?!options_.allowPythonBdfAdapter:!options_.allowMatlabOde15sAdapter))unsupported("Hybrid target export requires --scientific-adapters and the target BDF adapter opt-in.",value.span);
        const auto model=value.children[0]->ode;if(!model)unsupported("Hybrid target requires its resolved ODE model.",value.span);
        std::vector<Type> signature{Type::Real};for(const auto&state:model->states)signature.push_back(state.type);for(const auto&p:model->parameters)signature.push_back(p.type);bool indexedReset=false;
        for(unsigned k=1;k<3;++k){const auto&callable=value.children[k];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;if(!function||!function->captureNames.empty())unsupported("Hybrid target requires closed event/reset callbacks.",callable->span);const std::size_t skip=k==2&&function->parameters.size()==signature.size()+1?1:0;indexedReset=skip!=0;if(function->parameters.size()!=signature.size()+skip||(skip&&function->parameters[0].type!=Type::Real))unsupported("Hybrid callback arity/index layout differs from its ODE.",callable->span);for(std::size_t i=0;i<signature.size();++i)if(function->parameters[i+skip].type!=signature[i])unsupported("Hybrid callback types/order must match(time,states...,parameters...).",callable->span);const auto outputs=function->results.empty()?std::vector<Type>{function->result}:function->results;if(k==1){if(outputs.empty()||!std::all_of(outputs.begin(),outputs.end(),[](Type type){return type==Type::Real;}))unsupported("Hybrid events require real scalar/tuple roots.",callable->span);}else{std::vector<Type> states;for(const auto&state:model->states)states.push_back(state.type);if(outputs!=states)unsupported("Hybrid reset must return the complete declared scalar state groups.",callable->span);}}
        bool indexedCost=false;if(reverse){const auto&objective=value.children[3];costSignature(objective->function?objective->function:objective->schema?objective->schema->function:nullptr,*model,false,objective->span);}
        static const std::set<std::string> allowed{"parameters","t0","t1","sample_step","method","jacobian","rtol","atol","max_steps","max_samples","max_seconds","max_bytes","event_direction","event_terminal","minimum_event_interval","grazing_tolerance","max_events","event_priority","simultaneous","event_time_tolerance","event_gradient_tolerance","sensitivities","sensitivity_parameters","sensitivity_initial"};if(value.children.size()>settingsIndex&&value.children[settingsIndex]->schema)for(const auto&field:value.children[settingsIndex]->schema->fields){if(reverse&&(field.name=="running_cost"||field.name=="event_cost")){const bool indexed=costSignature(field.schema?field.schema->function:nullptr,*model,field.name=="event_cost",value.children[settingsIndex]->span);if(field.name=="event_cost")indexedCost=indexed;}else if(!allowed.contains(field.name))unsupported("No hybrid target mapping for option "+field.name+".",value.children[settingsIndex]->span);}
        std::vector<std::string> args{(python()?"":"@")+modelName(model,value.span),expression(value.children[1]),expression(value.children[2])};if(reverse)args.push_back(expression(value.children[3]));args.push_back(expression(value.children[initialIndex]));args.push_back(value.children.size()>settingsIndex?expression(value.children[settingsIndex]):helper("record",{list({},true),list({},true)}));args.push_back(modelMetadata(*model,indexedReset,value.span,indexedCost));return helper(reverse?"hybrid_adjoint":"hybrid",args);
    }
#include "portable_ode_frontend.inc"
#include "portable/pde_flux_frontend.inc"
    std::string ode(const Expr& value){
        const auto& model=*value.ode;std::map<std::string,ExprPtr> args;for(std::size_t n=0;n<value.children.size();++n)args[value.argumentNames[n]]=value.children[n];
        if(explicitOdeMethod(value))return explicitOde(value,model,std::move(args));
        if((python()&&!options_.allowPythonBdfAdapter)||(!python()&&!options_.allowMatlabOde15sAdapter))unsupported("ODE export requires explicit opt-in to the SciPy BDF or MATLAB ode15s adapter.",value.span);
        std::vector<std::string> names,widths,initial,parameters,settings;
        for(const auto& state:model.states){if(state.type!=Type::Real&&state.type!=Type::Pentarnion)unsupported("This ODE export adapter supports real and Pentarnion scalar states; array/generic/complex state adapters require separate coefficient mappings.",state.span);names.push_back(q(state.name));widths.push_back(state.type==Type::Pentarnion?"5":"1");initial.push_back(cast(expression(args.at(state.name)),state.type));args.erase(state.name);}
        for(const auto& parameter:model.parameters){if(parameter.type!=Type::Real&&parameter.type!=Type::Pentarnion)unsupported("The BDF target supports real and Pentarnion scalar parameters.",parameter.span);parameters.push_back(cast(expression(args.at(parameter.name)),parameter.type));args.erase(parameter.name);}
        const std::set<std::string> allowed{"t0","t1","sample_step","method","jacobian","rtol","atol","events","event_direction","event_terminal","sensitivities","sensitivity_parameters","sensitivity_initial","sensitivity_method","sensitivity_error_control","mass","initial_step","max_step"};
        for(const auto& [key,argument]:args){
            if(!allowed.contains(key))unsupported("No validated export mapping for ODE option "+key+".",argument->span);
            if((key=="method"&&!(argument->kind==ExprKind::StringLiteral&&argument->text=="bdf"))||(key=="jacobian"&&!(argument->kind==ExprKind::StringLiteral&&argument->text=="analytic")))unsupported("This ODE target adapter requires explicit method=bdf and compiler-generated analytic Jacobians.",argument->span);
            if(key=="events")validateOdeEvents(argument,model);
            settings.push_back(q(key)+(python()?":":",")+expression(argument));
        }
        std::string config=python()?"{":"struct(";for(std::size_t n=0;n<settings.size();++n){if(n)config+=",";config+=settings[n];}config+=python()?"}":")";
        return helper("ode",{(python()?"":"@")+modelName(value.ode,value.span),list(names,true),list(widths),list(initial,true),list(parameters,true),config});
    }
    std::string expression(const ExprPtr& pointer,const std::string& indexBase={},std::size_t axis=0,std::size_t total=0){
        if(!pointer)unsupported("Missing checked expression.",{});
        const auto& value=*pointer;
        if(inModel_&&matrix(value.type))unsupported("Target ODE analytic AD currently supports scalar real/Pentarnion expressions; array subexpressions require a separate checked derivative adapter.",value.span);
        const auto sub=[&](std::size_t n){return expression(value.children.at(n),indexBase,axis,total);};
        switch(value.kind){
        case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:return value.text;
        case ExprKind::StringLiteral:if(!python()&&value.text.find_first_of("\n\r")!=std::string::npos)unsupported("MATLAB multiline string export is not supported.",value.span);return q(value.text);
        case ExprKind::Reference:
            if(value.type==Type::Pentarnion&&(value.text=="i"||value.text=="j"||value.text=="k"||value.text=="ell"))return helper("basis",{value.text=="i"?"1":value.text=="j"?"2":value.text=="k"?"3":"4"});
            if(value.type==Type::Function)if(const auto function=resolvedFunction(value))return (python()?"":"@")+functionName(function,value.span);
            if(value.type==Type::ArraySeries)unsupported("Array-state export requires a checked shape adapter.",value.span);
            return identifier(value.text);
        case ExprKind::Group:return "("+sub(0)+")";
        case ExprKind::Unary:
            if(genericElement(value.children[0]->type)){
                if(value.text=="+")return sub(0);
                if(value.text!="-"||value.children[0]->type==Type::ElementSeries)
                    unsupported("This algebra unary operator has no portable adapter.",value.span);
                const auto table=genericTable(genericSchema(value),value.span);
                if(value.children[0]->type==Type::ElementMatrix)
                    return generic("array_bin",{table,q("*"),"-1",sub(0),boolean(false),boolean(true)});
                return generic("bin",{table,q("*"),"-1",sub(0)});
            }
            if(python())return value.text=="+"?"(+"+sub(0)+")":value.text=="-"?"(-"+sub(0)+")":matrix(value.children[0]->type)?"np.logical_not("+sub(0)+")":"(not p_truth("+sub(0)+"))";
            return helper("unary",{q(value.text),sub(0)});
        case ExprKind::Binary:{
            if(genericElement(value.children[0]->type)||genericElement(value.children[1]->type)){
                auto left=sub(0);
                auto right=sub(1);
                return genericBinary(value,std::move(left),std::move(right));
            }
            if(!inModel_&&value.text=="\\")return call("solveleft",{sub(0),sub(1)});
            if(!inModel_&&value.text=="/"&&value.children[1]->type==Type::Pentarnion)return call("solveright",{sub(1),sub(0)});
            if(value.text=="\\"||((value.text=="/"||value.text=="./")&&(value.children[1]->type==Type::Pentarnion||value.children[1]->type==Type::PentarnionMatrix||(value.text=="/"&&matrix(value.children[1]->type)))))unsupported("Equation division requires a validated target adapter.",value.span);
            if(value.text=="^"&&matrix(value.children[0]->type))unsupported("Matrix powers require a validated target adapter.",value.span);
            if((value.text=="^"||value.text==".^")&&(value.children[0]->type==Type::Pentarnion||value.children[0]->type==Type::PentarnionMatrix)&&value.children[1]->kind!=ExprKind::IntegerLiteral)unsupported("Portable Pentarnion powers currently require a nonnegative integer literal.",value.span);
            if(value.text=="&&"||value.text=="||")return "("+helper("truth",{sub(0)})+(python()?(value.text=="&&"?" and ":" or "):value.text)+helper("truth",{sub(1)})+")";
            return helper("bin",{q(value.text=="~="?"!=":value.text),sub(0),sub(1),boolean(matrix(value.children[0]->type)),boolean(matrix(value.children[1]->type))});
        }
        case ExprKind::PentConstructor:{std::vector<std::string> args;for(std::size_t n=0;n<5;++n)args.push_back(sub(n));return python()?"Penta("+list(args)+")":helper("coefficients",args);}
        case ExprKind::MatrixLiteral:{std::vector<std::string> rows;std::size_t at=0;for(const auto width:value.rowWidths){std::vector<std::string> cells;for(std::size_t c=0;c<width;++c)cells.push_back(sub(at++));rows.push_back(list(cells,true));}auto literal=helper("mat",{list(rows,true)});return value.type==Type::ElementMatrix?cast(std::move(literal),value.type,value.schema,value.span):literal;}
        case ExprKind::Range:return helper("range",{sub(0),sub(1),sub(2)});
        case ExprKind::EndIndex:if(indexBase.empty())unsupported("end requires an exported index context.",value.span);return helper("end",{indexBase,std::to_string(axis),std::to_string(total)});
        case ExprKind::AllIndices:return python()?"None":q("all");
        case ExprKind::Index:{const auto base=sub(0);return helper("get",{base,selectors(base,{value.children.begin()+1,value.children.end()})});}
        case ExprKind::Transpose:
            if(value.children[0]->type==Type::Element||value.children[0]->type==Type::ElementMatrix)
                return generic("transpose",{genericTable(genericSchema(value),value.span),sub(0),
                    boolean(value.text=="'"),boolean(value.children[0]->type==Type::ElementMatrix)});
            return helper("transpose",{sub(0),boolean(value.text=="'")});
        case ExprKind::OdeSolve:return ode(value);
        case ExprKind::Member:
            if(value.children[0]->type==Type::Algebra){
                if(!value.schema||!value.schema->algebra)
                    unsupported("A basis member requires a checked immutable table.",value.span);
                const auto& basis=value.schema->algebra->basis();
                const auto member=std::find(basis.begin(),basis.end(),value.text);
                if(member==basis.end())unsupported("Unknown algebra basis member.",value.span);
                return generic("basis",{genericDefinition(value.children[0]),std::to_string(std::distance(basis.begin(),member))});
            }
            if(value.type==Type::Function)if(const auto function=resolvedFunction(value))return (python()?"":"@")+functionName(function,value.span);
            if(value.children[0]->type!=Type::Solution&&value.children[0]->type!=Type::Record)unsupported("This member export requires a record or solution adapter.",value.span);
            return helper("member",{sub(0),q(value.text)});
        case ExprKind::FunctionHandle:return (python()?"":"@")+functionName(resolvedFunction(value),value.span);
        case ExprKind::TupleLiteral:{std::vector<std::string> values;for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return python()?"tuple("+list(values)+")":list(values,true);}
        case ExprKind::Lambda:{if(!value.function||value.function->body.size()!=1||value.function->body[0].kind!=StatementKind::Return)unsupported("Only a checked expression lambda has a portable adapter.",value.span);const auto&f=*value.function;std::string parameters;std::vector<std::string>kinds;for(const auto&p:f.parameters){if(!parameters.empty())parameters+=",";parameters+=identifier(p.name);kinds.push_back(q(typeName(p.type)));}const auto body=expression(f.body[0].expression);std::vector<std::string> captures;for(const auto&name:f.captureNames){if(!parameters.empty())parameters+=",";parameters+=identifier(name);captures.push_back(identifier(name));}return helper("closure",{python()?"lambda "+parameters+": "+body:"@("+parameters+")"+body,list(kinds,true),list(captures,true)});}
        case ExprKind::Call:case ExprKind::Invoke:{
            if(const auto function=resolvedFunction(value)){
                std::vector<std::string> args;const std::size_t start=value.kind==ExprKind::Invoke?1:0;
                std::vector<std::string> suppliedNames,parameterNames,parameterKinds,defaults;
                for(std::size_t n=start;n<value.children.size();++n){args.push_back(sub(n));suppliedNames.push_back(q(n<value.argumentNames.size()?value.argumentNames[n]:""));}
                for(std::size_t n=0;n<function->parameters.size();++n){parameterNames.push_back(q(function->parameters[n].name));parameterKinds.push_back(q(typeName(function->parameters[n].type)));defaults.push_back(n<function->parameterDefaults.size()&&function->parameterDefaults[n]?expression(function->parameterDefaults[n]):(python()?"None":"[]"));}
                return helper("invoke",{(python()?"":"@")+functionName(function,value.span),list(parameterNames,true),list(parameterKinds,true),list(suppliedNames,true),list(args,true),list(defaults,true)});
            }
            if(value.kind==ExprKind::Invoke){if(std::any_of(value.argumentNames.begin(),value.argumentNames.end(),[](const auto&name){return !name.empty();}))unsupported("Dynamic named/default callback export requires a statically resolved function signature.",value.span);std::string out=sub(0)+"(";for(std::size_t n=1;n<value.children.size();++n){if(n>1)out+=",";out+=sub(n);}return out+")";}
            if(value.function||bound_.contains(value.text)){if(std::any_of(value.argumentNames.begin(),value.argumentNames.end(),[](const auto&name){return !name.empty();}))unsupported("A dynamic callback requires normalized positional arguments in the target adapter.",value.span);std::string out=identifier(value.text)+"(";for(std::size_t n=0;n<value.children.size();++n){if(n)out+=",";out+=sub(n);}return out+")";}
            if(auto portable=genericCall(value))return std::move(*portable);
            if(auto portable=reproductionCall(value))return std::move(*portable);
            if(value.text=="lsqfit"||value.text=="lsqnonlin"||value.text=="curvefit")return scientific(value);
            if(value.text=="minimize")return scientificMinimize(value);
            if(value.text=="pdeflux")return portableFlux(value);
            if(value.text=="pdesolve"||value.text=="pdecoeff")return pde(value);
            if(value.text=="mechanics")return mechanics(value);
            if(value.text=="masssolve")return massSolve(value);
            if(value.text=="hybridsolve"||value.text=="hybridval"||value.text=="hybridadjoint")return hybrid(value);
            if(value.text=="odeadjoint")return adjoint(value);
            static const std::set<std::string> odeQueries{"odesens","odeevents","odestats","deval"};
            if(odeQueries.contains(value.text)){
                std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));
                if(!explicitOde_)return helper("ode_query",values);
                std::string query=python()?"penta_ode_query(p_runtime.p_ode_query":"penta_explicit_ode('query'";
                for(const auto& argument:values)query+=","+argument;
                return query+")";
            }
            static const std::set<std::string> geometryCalls{"curvegeometry","surf","imagesc","contour","isosurface"};
            if(geometryCalls.contains(value.text)){std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return helper("geometry",values);}
            static const std::set<std::string> graphCalls{"graph","digraph","graphinfo","graphcomponents","components","shortestpath","spanningtree","toposort","centrality","graphlaplacian","graphadjacency","graphlayout","graphcycle","plotgraph"};
            if(graphCalls.contains(value.text)){if(!options_.allowScientificAdapters)unsupported("Graph target adapters require explicit --scientific-adapters opt-in.",value.span);std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return helper("graph",values);}
            if(value.text=="options"){std::vector<std::string> fields,values;for(std::size_t n=0;n<value.children.size();++n){if(n>=value.argumentNames.size()||value.argumentNames[n].empty())unsupported("Portable records require checked named fields.",value.span);fields.push_back(q(value.argumentNames[n]));values.push_back(sub(n));}return helper("record",{list(fields,true),list(values,true)});}
            const std::set<std::string> supported{"sin","cos","exp","sinh","cosh","sqrt","log","tan","tanh","abs","floor","ceil","assert","coeff","scalar","pure","conj","norm2","norm","reshape","zeros","ones","eye","linspace","size","numel","length","transpose","find","logical","diag","sum","mean","toc","commutator","associator","complex","realpart","imagpart","linsolve","solveleft","solveright","leftop","rightop","inv","det"};
            if(!supported.contains(value.text))unsupported("No validated export adapter for call "+value.text+".",value.span);
            if(inModel_&&(value.text=="linsolve"||value.text=="solveleft"||value.text=="solveright"||value.text=="leftop"||value.text=="rightop"||value.text=="inv"||value.text=="det"))unsupported("Target ODE Jacobians do not substitute numerical equation/factorization calls for compiled scalar AD.",value.span);
            if((value.text=="inv"||value.text=="det")&&!value.children.empty()&&(value.children[0]->type==Type::Pentarnion||value.children[0]->type==Type::PentarnionMatrix))unsupported("Export determinants/inverses require real matrices or explicit leftop/rightop coefficient operators.",value.span);
            if(!python()&&(value.text=="sum"||value.text=="mean")&&!value.children.empty()&&value.children[0]->type==Type::PentarnionMatrix)unsupported("MATLAB Pentarnion array reductions are not validated.",value.span);
            std::vector<std::string> args;for(std::size_t n=0;n<value.children.size();++n)args.push_back(sub(n));return call(value.text=="scalar"?"scalarpart":value.text=="pure"?"purepart":value.text=="realpart"?"real":value.text=="imagpart"?"imag":value.text,args);
        }
        default:unsupported("Unsupported checked expression kind in portable export.",value.span);
        }
    }
    void block(const std::vector<Statement>& statements){for(const auto& statement:statements)one(statement);}
    void one(const Statement& statement){
        const auto expr=[&]{return expression(statement.expression);};std::vector<std::string> args;
        switch(statement.kind){
        case StatementKind::Directive:case StatementKind::Import:case StatementKind::FunctionDefinition:case StatementKind::OdeDefinition:return;
        case StatementKind::Declaration:case StatementKind::Assignment:{
            auto value=expr();
            emit(identifier(statement.name)+" = "+cast(std::move(value),statement.declaredType,
                statement.declaredSchema?statement.declaredSchema:statement.expression->schema,statement.span),
                statement.span);bound_.insert(statement.name);return;
        }
        case StatementKind::IndexedAssignment:{
            const auto base=identifier(statement.name);
            auto right=expr();
            if(statement.declaredType==Type::ElementMatrix)
                right=cast(std::move(right),statement.expression->type==Type::ElementMatrix||matrix(statement.expression->type)
                    ?Type::ElementMatrix:Type::Element,statement.declaredSchema,statement.span);
            emit(base+" = "+helper("set",{base,selectors(base,statement.arguments),std::move(right)}),statement.span);return;
        }
        case StatementKind::Expression:emit(expr(),statement.span);return;
        case StatementKind::Destructure:{const auto values="p_tuple_"+std::to_string(temporary_++);emit(values+" = "+expr(),statement.span);for(std::size_t n=0;n<statement.names.size();++n)if(statement.names[n]!="_"){emit(identifier(statement.names[n])+" = "+(python()?values+"["+std::to_string(n)+"]":values+"{"+std::to_string(n+1)+"}"),statement.span);bound_.insert(statement.names[n]);}return;}
        case StatementKind::Display:for(const auto& arg:statement.arguments)args.push_back(expression(arg));emit(call("display",args),statement.span);return;
        case StatementKind::Clear:case StatementKind::ClearConsole:
            if(!initialResets_.contains(&statement))
                unsupported("Portable export accepts workspace and console resets only at the start of the script.",statement.span);
            emit(python()?"# Initial Studio workspace or console reset.":"% Initial Studio workspace or console reset.",statement.span);
            return;
        case StatementKind::If:case StatementKind::While:{
            emit((statement.kind==StatementKind::If?"if ":"while ")+helper("truth",{expr()})+(python()?":":""),statement.span);++depth_;if(statement.body.empty()&&python())emit("pass");block(statement.body);--depth_;
            if(!statement.alternative.empty()){emit(python()?"else:":"else",statement.span);++depth_;block(statement.alternative);--depth_;}if(!python())emit("end");return;
        }
        case StatementKind::For:{
            const auto name=identifier(statement.name),saved="p_saved_"+std::to_string(temporary_++),values="p_values_"+std::to_string(temporary_++),counter="p_index_"+std::to_string(temporary_++);const bool restore=bound_.contains(statement.name);
            if(restore)emit(saved+" = "+name,statement.span);
            emit(values+" = "+expr(),statement.span);
            emit(python()?"for "+name+" in np.asarray("+values+").ravel(order='F'):":"for "+counter+" = 1:numel("+values+")",statement.span);++depth_;
            if(!python())emit(name+" = "+helper("get",{values,list({counter},true)}),statement.span);
            if(statement.body.empty()&&python())emit("pass");
            block(statement.body);--depth_;if(!python())emit("end");
            if(restore)emit(name+" = "+saved,statement.span);else emit(python()?"if "+q(name)+" in locals(): del "+name:"clear "+name,statement.span);return;
        }
        case StatementKind::Break:emit("break",statement.span);return;
        case StatementKind::Continue:emit("continue",statement.span);return;
        case StatementKind::Return:{
            std::string output;
            if(!statement.expression) output=python()?"None":"[]";
            else if(activeFunction_&&activeFunction_->results.size()>1&&statement.expression->kind==ExprKind::TupleLiteral){
                std::vector<std::string> values;
                for(std::size_t k=0;k<activeFunction_->results.size();++k){
                    const auto schema=activeFunction_->resultSchema&&k<activeFunction_->resultSchema->elements.size()
                        ?activeFunction_->resultSchema->elements[k].schema:nullptr;
                    const auto& child=statement.expression->children[k];
                    values.push_back(cast(expression(child),activeFunction_->results[k],schema?schema:child->schema,child->span));
                }
                output=python()?"tuple("+list(values)+")":list(values,true);
            }else if(activeFunction_) output=cast(expr(),activeFunction_->result,
                activeFunction_->resultSchema?activeFunction_->resultSchema:statement.expression->schema,statement.span);
            else output=expr();
            emit(python()?"return "+output:(statement.expression?"p_result = "+output+"; return":"return"),statement.span);return;
        }
        case StatementKind::Tic:emit(call("tic",{}),statement.span);return;
        case StatementKind::Toc:emit(call("display",{call("toc",{})}),statement.span);return;
        case StatementKind::Figure:emit(python()?"p_figure("+(statement.expression?expr():"None")+","+(statement.figureName?q(*statement.figureName):"None")+")":"figure("+(statement.expression?expr():"")+")",statement.span);return;
        case StatementKind::Subplot:for(const auto& a:statement.arguments)args.push_back(expression(a));emit((python()?"plt.subplot(":"subplot(")+args[0]+","+args[1]+","+args[2]+")",statement.span);return;
        case StatementKind::Plot:{
            for(const auto& a:statement.arguments)args.push_back(expression(a));
            if(python())emit("p_plot("+std::to_string(statement.dimensions)+","+list({std::to_string(statement.axes[0]),std::to_string(statement.axes[1]),std::to_string(statement.axes[2])})+","+list(args)+")",statement.span);
            else if(statement.axes[0]<0){std::string text=statement.dimensions==2?"plot(":"plot3(";for(std::size_t n=0;n<args.size();++n){if(n)text+=",";text+=args[n];}emit(text+")",statement.span);}
            else {emit("hold on",statement.span);for(const auto& a:args){std::vector<std::string> coords;for(int axis=0;axis<statement.dimensions;++axis)coords.push_back(call("coeff",{a,std::to_string(statement.axes[axis])}));std::string text=statement.dimensions==2?"quiver(0,0,":"quiver3(0,0,0,";for(std::size_t n=0;n<coords.size();++n){if(n)text+=",";text+=coords[n];}emit(text+",0)",statement.span);}emit("hold off",statement.span);}return;
        }
        case StatementKind::SetTitle:case StatementKind::SetXLabel:case StatementKind::SetYLabel:case StatementKind::SetZLabel:case StatementKind::SetCaption:{
            if(statement.kind==StatementKind::SetCaption)unsupported("Caption placement has no validated portable figure adapter.",statement.span);
            const std::string name=statement.kind==StatementKind::SetTitle?"title":statement.kind==StatementKind::SetXLabel?"xlabel":statement.kind==StatementKind::SetYLabel?"ylabel":"zlabel";
            if(python()&&name=="zlabel")emit("plt.gca().set_zlabel("+q(statement.text)+")",statement.span);else emit((python()?"plt.":"")+name+"("+q(statement.text)+")",statement.span);return;
        }
        case StatementKind::CloseAllFigures:emit(python()?"plt.close('all')":"close all",statement.span);return;
        case StatementKind::CloseFigure:emit((python()?"plt.close(":"close(")+expr()+")",statement.span);return;
        case StatementKind::ClearFigure:emit(python()?"plt.clf()":"clf",statement.span);return;
        default:unsupported("This Studio statement has no validated portable export adapter.",statement.span);
        }
    }
    static bool figureExpression(const ExprPtr& expression){
        if(!expression)return false;
        static const std::set<std::string> names{
            "surf","imagesc","contour","isosurface","plotgraph","exportgraphics"};
        return (expression->kind==ExprKind::Call&&names.contains(expression->text))||
            std::any_of(expression->children.begin(),expression->children.end(),figureExpression);
    }
    static bool figureStatement(const Statement& statement){
        switch(statement.kind){
        case StatementKind::Figure:case StatementKind::Plot:case StatementKind::Subplot:
        case StatementKind::CloseAllFigures:case StatementKind::CloseFigure:case StatementKind::ClearFigure:
        case StatementKind::SetTitle:case StatementKind::SetXLabel:case StatementKind::SetYLabel:case StatementKind::SetZLabel:
            return true;
        default:break;
        }
        return figureExpression(statement.expression)||
            std::any_of(statement.arguments.begin(),statement.arguments.end(),figureExpression)||
            std::any_of(statement.body.begin(),statement.body.end(),figureStatement)||
            std::any_of(statement.alternative.begin(),statement.alternative.end(),figureStatement);
    }
    void collect(const std::vector<Statement>& statements,const std::string& source,
                 std::optional<SourceSpan> importSite={}){
        for(const auto& statement:statements){
            explicitOde_=explicitOde_||containsExplicitOde(statement.expression)||
                std::any_of(statement.arguments.begin(),statement.arguments.end(),containsExplicitOde);
            if(statement.kind==StatementKind::ObjectDefinition)
                unsupported("Class and interface definitions require a portable object model adapter.",
                            importSite.value_or(statement.span));
            if(statement.extensionManifest)
                unsupported("Studio native extension imports require the Studio extension host.",
                            importSite.value_or(statement.span));
            figures_=figures_||figureStatement(statement);
            if(statement.kind==StatementKind::Import&&statement.module){
                moduleAliases_[source+"::"+statement.name]=statement.moduleId;
                if(imports_.insert(statement.module.get()).second)
                    collect(statement.module->statements,statement.moduleId,importSite.value_or(statement.span));
            }
            if(statement.function&&std::none_of(functions_.begin(),functions_.end(),[&](const auto& f){return f.definition==statement.function;})){
                const auto& function=*statement.function;
                figures_=figures_||
                    std::any_of(function.body.begin(),function.body.end(),figureStatement)||
                    std::any_of(function.parameterDefaults.begin(),function.parameterDefaults.end(),figureExpression);
                explicitOde_=explicitOde_||
                    std::any_of(function.body.begin(),function.body.end(),statementUsesExplicitOde)||
                    std::any_of(function.parameterDefaults.begin(),function.parameterDefaults.end(),containsExplicitOde);
                functions_.push_back({statement.function,source,"p_function_"+std::to_string(functions_.size())+"_"+identifier(function.name)});
            }
            if(statement.ode&&statement.kind==StatementKind::OdeDefinition)models_.push_back({statement.ode,source,"p_model_"+std::to_string(models_.size())});
            collect(statement.body,source,importSite);
            collect(statement.alternative,source,importSite);
        }
    }
    void functions(){
        for(const auto& entry:functions_){source_=entry.source;const auto& f=*entry.definition;if(!f.captureNames.empty())unsupported("Captured named functions require an explicit closure declaration adapter; expression lambdas are supported.",f.span);
            std::string signature;for(const auto& parameter:f.parameters){if(!signature.empty())signature+=",";signature+=identifier(parameter.name);}
            emit(python()?"def "+entry.name+"("+signature+"):":"function p_result = "+entry.name+"("+signature+")",f.span);++depth_;bound_.clear();
            if(!python()&&f.result==Type::Void)emit("p_result = []",f.span);
            for(std::size_t i=0;i<f.parameters.size();++i){
                const auto& parameter=f.parameters[i];
                bound_.insert(parameter.name);
                if(parameter.type==Type::Element||parameter.type==Type::ElementMatrix){
                    const auto name=identifier(parameter.name);
                    const auto schema=i<f.parameterSchemas.size()&&f.parameterSchemas[i]?f.parameterSchemas[i]:parameter.schema;
                    emit(name+" = "+cast(name,parameter.type,schema,parameter.span),parameter.span);
                }
            }
            if(f.body.empty()&&python())emit("pass");
            activeFunction_=&f;
            block(f.body);
            activeFunction_=nullptr;
            --depth_;
            if(!python())emit("end");
        }
        for(const auto& entry:models_){source_=entry.source;const auto& m=*entry.definition;emit(python()?"def "+entry.name+"(p_time,p_state,p_parameters):":"function p_result = "+entry.name+"(p_time,p_state,p_parameters)",m.span);++depth_;emit(identifier(m.timeName)+" = p_time",m.span);std::size_t offset=0;bool genericState=false;
            for(const auto& state:m.states){
                if(state.type!=Type::Real&&state.type!=Type::Pentarnion&&state.type!=Type::Element)unsupported("Export ODE state types require checked scalar coordinate groups.",state.span);
                const auto width=coordinateWidth(state.type,state.schema);
                const auto first=std::to_string(offset+(python()?0:1)),last=std::to_string(offset+width);
                const auto group=python()?"p_state["+first+(state.type==Type::Real?"":":"+last)+"]":"p_state("+first+(state.type==Type::Real?"":":"+last)+")";
                auto initial=group;
                if(state.type==Type::Pentarnion)initial=python()?"Penta("+group+")":"struct('c',reshape("+group+",1,5))";
                if(state.type==Type::Element){genericState=true;initial=generic("element",{genericTable(state.schema,state.span),group});}
                emit(identifier(state.name)+" = "+initial,state.span);offset+=width;
            }
            for(std::size_t n=0;n<m.parameters.size();++n){if(m.parameters[n].type!=Type::Real&&m.parameters[n].type!=Type::Pentarnion&&m.parameters[n].type!=Type::Element)unsupported("Export ODE parameter types require checked scalar coordinate groups.",m.parameters[n].span);emit(identifier(m.parameters[n].name)+" = p_parameters"+(python()?"["+std::to_string(n)+"]":"{"+std::to_string(n+1)+"}"),m.parameters[n].span);}
            std::vector<std::string> derivatives;
            inModel_=true;
            for(std::size_t n=0;n<m.derivatives.size();++n){
                const auto& derivative=m.derivatives[n];
                const auto& state=m.states[n];
                derivatives.push_back(cast(expression(derivative),state.type,state.schema,derivative->span));
            }
            inModel_=false;
            const auto packed=genericState?generic("pack",{list(derivatives,true)}):helper("pack",{list(derivatives,true)});
            emit((python()?"return ":"p_result = ")+packed,m.span);--depth_;if(!python())emit("end");
        }
    }
    void addRuntimeNotices(){
        result_.files.push_back({"PENTARNION-RUNTIME-LICENSE.txt",licence_text::apache});
        result_.files.push_back({"PENTARNION-RUNTIME-NOTICE.txt",licence_text::notice});
        result_.files.push_back({"PENTARNION-RUNTIME-README.txt",
            "Pentarnion Studio runtime companions\n\n"
            "The included first-party penta runtime/helper files are provided under\n"
            "Apache-2.0; retain the accompanying full licence and attribution notice.\n"
            "This notice does not assign a licence to your own model, input data or\n"
            "generated application statements. Third-party libraries and MATLAB/Python\n"
            "dependencies retain their own terms; these companions do not replace them.\n"
            "Source and build information: https://github.com/poshtkohi/pentarnion-studio\n"});
    }
    void addPythonDependencies(){
        std::string requirements=
#ifdef PENTA_DISTRIBUTION_BUILD
            "# Use 64-bit CPython 3.10+ on Windows for the included runtime extension.\n";
#else
            "# Use Python 3.10+.\n";
#endif
        requirements+="# Install: python -m pip install -r requirements.txt\n"
                      "# Run: python exported.py\n"
                      "numpy\n";
        if(scipy_)requirements+="scipy>=1.14\n";
        if(figures_)requirements+="matplotlib\n";
        result_.files.push_back({"requirements.txt",std::move(requirements)});

        std::string notices=
            "Python dependencies\n\n"
            "Install the packages listed in requirements.txt using your Python environment.\n"
            "Each package supplies its applicable licence and attribution notices.\n\n"
            "NumPy: https://pypi.org/project/numpy/\n";
        if(scipy_)notices+="SciPy: https://pypi.org/project/scipy/\n";
        if(figures_)notices+="Matplotlib: https://pypi.org/project/matplotlib/\n";
#ifdef PENTA_DISTRIBUTION_BUILD
        notices+="\nCompiled runtime penta_export_runtime.pyd\n\n"
                 "The extension uses Cython-generated code. The Cython copying notice follows.\n"
                 "The complete Apache 2.0 text is in PENTARNION-RUNTIME-LICENSE.txt.\n\n";
        notices+=licence_text::cythonCopying;
        notices+="\nThe statically linked GCC runtime portions carry the following "
                 "GPL and GCC Runtime Library Exception texts.\n\n";
        notices+=licence_text::gpl;
        notices+="\n";
        notices+=licence_text::gccException;
#endif
        result_.files.push_back({"PYTHON-DEPENDENCY-NOTICES.txt",std::move(notices)});
    }
public:
    Emitter(Target target,Options options):target_(target),options_(std::move(options)),source_(options_.sourceName){}
    Result run(const AnalysisResult& checked){
        try{
            for(const auto& statement:checked.program.statements){
                if(statement.kind==StatementKind::Directive)continue;
                if(statement.kind==StatementKind::ClearConsole||
                   (statement.kind==StatementKind::Clear&&statement.names.empty()))
                    initialResets_.insert(&statement);
                else break;
            }
            collect(checked.program.statements,source_);
            emit(python()?"# Exported from checked Pentarnion AST; explicit operand order retained.":"% Exported from checked Pentarnion AST; explicit operand order retained.");
#ifdef PENTA_DISTRIBUTION_BUILD
            const std::vector<std::string> required=python()?std::vector<std::string>{"penta_export_runtime.pyd"}:std::vector<std::string>{"penta_runtime_native.mexw64","penta_runtime.m","penta_dual.m","penta_runtime_bind.m","penta_runtime_context.m"};
            for(const auto& name:required)if(!options_.compiledRuntimeFiles.contains(name)||options_.compiledRuntimeFiles.at(name).empty())unsupported("Export requires the matching installed compiled target runtime component: "+name,{});
            if(python()){emit("import os as _penta_os, sys as _penta_sys");emit("_penta_sys.path.insert(0, _penta_os.path.dirname(_penta_os.path.abspath(__file__)))");}
#endif
            if(python()){emit("import penta_export_runtime as p_runtime");emit("from penta_export_runtime import *");if(figures_)emit("import matplotlib.pyplot as plt");}
            const auto importOffset=stream_.tellp();
            const auto importLine=line_;
            std::ostringstream gamma;gamma<<std::setprecision(17)<<checked.program.gamma;emit(python()?"p_runtime.GAMMA = "+gamma.str():helper("init",{gamma.str()}));
            if(python())functions();
            source_=options_.sourceName;bound_.clear();block(checked.program.statements);if(!python())functions();
            if(python()&&figures_)emit("if __name__ == '__main__': plt.show()");
            auto script=stream_.str();
            if(python()){
                std::string imports;
                if(reproduction_)imports+="from penta_repro import reproduce as penta_repro\n";
                if(explicitOde_)imports+="from penta_explicit_ode import penta_explicit_ode, penta_ode_query\n";
                if(portableFlux_)imports+="from penta_flux import penta_flux\n";
                if(!genericTables_.empty())imports+="from penta_generic import penta_generic, penta_generic_table\n";
                const auto insertedLines=std::count(imports.begin(),imports.end(),'\n');
                script.insert(static_cast<std::size_t>(importOffset),imports);
                for(auto& item:result_.sourceMap)if(item.line>=importLine)item.line+=insertedLines;
            }
            result_.files.push_back({python()?"exported.py":"exported.m",std::move(script)});
#ifdef PENTA_DISTRIBUTION_BUILD
            for(const auto& name:required)result_.files.push_back({name,options_.compiledRuntimeFiles.at(name)});
#else
            result_.files.push_back({python()?"penta_export_runtime.py":"penta_runtime.m",python()?pythonRuntime:matlabRuntime});
            if(!python()&&(!models_.empty()||options_.allowScientificAdapters))result_.files.push_back({"penta_dual.m",matlabDual});
#endif
            if(reproduction_)result_.files.push_back({python()?"penta_repro.py":"penta_repro.m",python()?pythonRepro:matlabRepro});
            if(explicitOde_)result_.files.push_back({python()?"penta_explicit_ode.py":"penta_explicit_ode.m",python()?pythonPortableSolvers:matlabPortableSolvers});
            if(portableFlux_)result_.files.push_back({python()?"penta_flux.py":"penta_flux.m",python()?pythonFlux:matlabFlux});
            finishGeneric();
        }catch(const Unsupported& error){result_.diagnostics.push_back({Severity::Error,"X1601",error.text,error.span});result_.files.clear();result_.sourceMap.clear();}
        std::ostringstream report;
        report<<"{\n  \"schema\":1,\n  \"source\":"<<quote(options_.sourceName)
            <<",\n  \"target\":"<<quote(python()?"python":"matlab")
            <<",\n  \"supported\":"<<(result_.diagnostics.empty()?"true":"false")
            <<",\n  \"algebra\":\"A_gamma_v1\",\n  \"gamma\":"<<std::setprecision(17)<<checked.program.gamma;
        if(!genericTables_.empty()){
            report<<",\n  \"checked_algebra_tables\":[";
            bool first=true;
            for(const auto& [hash,table]:genericTables_){
                if(!first)report<<',';
                first=false;
                report<<"{\"hash\":"<<quote(hash)<<",\"name\":"<<quote(table->name())
                      <<",\"builtin\":"<<quote(table->builtinKind())<<",\"dimension\":"<<table->dimension()<<'}';
            }
            report<<']';
        }
        report
            <<",\n  \"integer_policy\":\"portable subset; exact int64 overflow parity not guaranteed\""
            <<",\n  \"numeric_policy\":\"binary64 target operations; Studio extended-accumulator overflow checks are not reproduced\""
            <<",\n  \"dependencies\":"
            <<(python()?std::string("[\"Python 3.10+\",\"NumPy\"")+
                (scipy_?",\"SciPy 1.14+\"":"")+(figures_?",\"Matplotlib\"":"")+"]":
                matlabOptimization_?"[\"MATLAB with script local functions\",\"Optimization Toolbox for the selected solver\"]":
                "[\"MATLAB with script local functions\"]")
#ifdef PENTA_DISTRIBUTION_BUILD
            <<",\n  \"runtime_delivery\":\"Windows x64 includes a CPython stable-ABI extension for the Python target or a MEX runtime for MATLAB. Checked portable helpers, when emitted, are provided as editable target code. Target language, solver and toolbox requirements remain.\""
#endif
            <<",\n  \"portable_reproduction\":"<<quote(reproduction_
                ?"Numeric CSV input without headers and optional header on output. Relative paths resolve beside the export. Portable figure output uses target rendering for PNG, SVG and PDF. Copy any input data beside the bundle."
                :"No file output or reference-data adapter is used by this export.")
            <<",\n  \"solver_mapping\":"<<quote(python()&&options_.allowPythonBdfAdapter?"Explicit opt-in: CVODE BDF -> scipy.integrate.solve_ivp BDF; generated AD1/AD2 analytic Jacobians, localized events, complete scalar real/Pentarnion trajectory sensitivities, independent adaptive trajectories. With scientific opt-in: regular state/time mass, hybrid indexed priority resets/saltation and actual continuous reverse cost adjoints using retained adaptive dense output.":!python()&&options_.allowMatlabOde15sAdapter?"Explicit opt-in: CVODE BDF -> MATLAB ode15s with BDF on; bundled AD1/AD2 analytic Jacobians, localized events and complete scalar real/Pentarnion trajectory sensitivities. With scientific opt-in: regular state/time mass, hybrid indexed priority resets/saltation and actual continuous reverse cost adjoints using retained adaptive dense output. Target adaptive and stopping policies differ.":"No ODE solver mapping enabled")
            <<",\n  \"scientific_mapping\":"<<quote(!options_.allowScientificAdapters?"No scientific solver mapping enabled":python()?"Explicit fitting: Ceres LM -> SciPy least_squares TRF; dogleg -> dogbox. NLopt lbfgs/nelder_mead/slsqp/cobyla/bobyqa/direct -> SciPy L-BFGS-B/Nelder-Mead/SLSQP/COBYLA/COBYQA/DIRECT. Scalar real unknown groups, target analytic AD or selected finite differences, robust losses/bounds/scales. Target iteration and stopping policies differ.":"Explicit fitting: Ceres LM -> MATLAB lsqnonlin LM without bounds, otherwise trust-region-reflective; dogleg -> trust-region-reflective. NLopt lbfgs -> fminunc quasi-newton or bounded fmincon interior-point; slsqp -> fmincon SQP; unbounded nelder_mead -> fminsearch. Bundled target AD or selected finite differences. Target iteration and stopping policies differ.")
            <<",\n  \"graph_mapping\":"<<quote(options_.allowScientificAdapters?"Checked real weighted directed/undirected multigraphs, complete edge IDs, loops, components, paths, cycle/forest/topological analysis, centralities, dense matrices, circular layouts and plotting. Canonical component labels; equal-cost path/tree choices may differ from Boost. MATLAB Dijkstra uses a bounded linear scan; Python uses a heap. Portable operation work allowance20million; dense matrices<=1million entries. No Studio worker scheduling.":"No graph mapping enabled")
            <<",\n  \"explicit_ode_mapping\":"<<quote(explicitOde_?(python()?"Studio ERK maps to SciPy RK45. Preserves requested samples, tolerances, checked scalar algebra coordinates and events. Target step selection can differ.":"Studio ERK maps to MATLAB ode45. Preserves requested samples, tolerances, checked scalar algebra coordinates and events. Target step selection can differ."):"No explicit Runge-Kutta solver used")
            <<",\n  \"pde_mapping\":"<<quote(options_.allowScientificAdapters?"Explicit1D real/Pentarnion FD or P1 consistent-mass FEM; RK4 or IMEX Euler with constant scalar diffusion and periodic/constant Dirichlet/homogeneous Neumann boundaries. Target sparseLU factors and serial callback scheduling, complete coefficient fields. No adaptive2D/3D FEM, PETSc, native cache or native-operation quota mapping.":"No PDE mapping enabled")
            <<",\n  \"conservative_pde_mapping\":"<<quote(portableFlux_?"1D periodic uniform grids, 2 to 4096 cells, real/Pentarnion/checked algebra fields, Rusanov flux, Euler or MC-limited SSPRK2 and per-coefficient conservation diagnostics. An eight-million-coordinate retained storage limit and target coordinate-work allowance apply. native_work is zero in target output because Studio's native instruction count is unavailable.":"No conservative PDE adapter is used by this export.")
            <<",\n  \"mechanics_mapping\":"<<quote(options_.allowScientificAdapters?"Real scalar coordinate groups: Newton RK4/position-force Verlet; Lagrangian RK4 with generated regular velocity-Hessian mass solve; Hamiltonian RK4/implicit midpoint with generated Hessian Newton matrix. Complete q/v/p, defined energy and retained-sample work diagnostics. Constraint/generalized-force/unit-aware and generic/fixed-array coordinate target mechanics remain unsupported.":"No mechanics mapping enabled")
            <<",\n  \"geometry_mapping\":\"Sampled curve estimates retain their discrete tangent/curvature formulas. Surf/imagesc/contour/isosurface map to target graphics; Python isosurface uses bounded marching tetrahedra, MATLAB its isosurface routine. Triangulations, contour interpolation, image shading and camera state can differ. No intrinsic geometry/atlas/chart/field differential-operator target adapter.\""
            <<",\n  \"limitations\":\"No native-cache/MEX reuse, shared Studio CPU scheduling, GPU/MPI mapping, GUI dock/tile mapping, captured named functions, unchecked algebra tables, native array-state exports, singular/general DAE or arbitrary language import. Target hybrid max_bytes bounds retained numeric results; target solver dense storage/object overhead differs. Reverse gradients approximate continuous-adjoint derivatives. Unsupported AST nodes fail export. Target arithmetic is binary64.\"\n}\n";
        result_.compatibilityReport=report.str();
        if(result_.diagnostics.empty()){
            addRuntimeNotices();
            if(python())addPythonDependencies();
            std::ostringstream map;map<<"{\"schema\":1,\"mappings\":[";for(std::size_t n=0;n<result_.sourceMap.size();++n){const auto& item=result_.sourceMap[n];if(n)map<<',';map<<"{\"file\":"<<quote(item.file)<<",\"line\":"<<item.line<<",\"source\":"<<quote(item.source)<<",\"offset\":"<<item.span.offset<<",\"length\":"<<item.span.length<<'}';}map<<"]}\n";
            result_.files.push_back({"source-map.json",map.str()});result_.files.push_back({"compatibility.json",result_.compatibilityReport});
        }
        return std::move(result_);
    }
};
}
bool Result::ok()const noexcept{return std::none_of(diagnostics.begin(),diagnostics.end(),[](const auto& d){return d.severity==language::Severity::Error;});}
Result exportProgram(const language::AnalysisResult& checked,Target target,const Options& options){
    if(!checked.ok()){Result result;result.diagnostics=checked.diagnostics;if(result.diagnostics.empty())result.diagnostics.push_back({language::Severity::Error,"X1600","Export requires a successful checked AST.",{}});return result;}
    return Emitter(target,options).run(checked);
}
}
