#include "code_export.hpp"
#include "export_licence_text.hpp"
#include "language/pde_flux_signature.hpp"
#include <algorithm>
#include <iomanip>
#include <functional>
#include <fstream>
#include <map>
#include <locale>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
namespace penta::algebra::universal::detail { [[nodiscard]] std::string sha256(std::string_view); }
namespace penta::exporting {
namespace {
using namespace language;
const char* pythonRuntime=
#include "python_runtime.inc"
#include "python_scientific.inc"
#include "python_optimize.inc"
#include "python_graph.inc"
#include "python_pde.inc"
#include "python_pde_grid.inc"
#include "python_geometry.inc"
#include "python_mechanics.inc"
#include "python_advanced_ode.inc"
#include "python_hybrid.inc"
#include "python_reverse.inc"
#include "python_plot_csv.inc"
#include "python_table_algebra.inc"
#include "python_symbolic.inc"
#include "python_core_project.inc"
#include "python_signal_export.inc"
#include "python_flux.inc"
#include "python_flux_lanes.inc"
#include "python_wave_plot.inc"
#include "python_collection_export.inc"
;
const char* matlabRuntime=
#include "matlab_runtime.inc"
#include "matlab_scientific.inc"
#include "matlab_optimize.inc"
#include "matlab_graph.inc"
#include "matlab_pde.inc"
#include "matlab_pde_grid.inc"
#include "matlab_geometry.inc"
#include "matlab_mechanics.inc"
#include "matlab_advanced_ode.inc"
#include "matlab_hybrid.inc"
#include "matlab_reverse.inc"
#include "matlab_plot_csv.inc"
#include "matlab_table_algebra.inc"
#include "matlab_symbolic.inc"
#include "matlab_core_project.inc"
#include "matlab_signal_export.inc"
#include "matlab_flux.inc"
#include "matlab_flux_lanes.inc"
#include "matlab_wave_plot.inc"
#include "matlab_collection_export.inc"
;
const char* matlabDual=
#include "matlab_dual.inc"
;
std::string quote(std::string_view text){std::string out="\"";for(unsigned char c:text){if(c=='\\'||c=='\"'){out+='\\';out+=char(c);}else if(c=='\n')out+="\\n";else if(c=='\r')out+="\\r";else if(c=='\t')out+="\\t";else if(c<32){std::ostringstream hex;hex<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<unsigned(c);out+=hex.str();}else out+=char(c);}return out+'"';}
std::string identifier(std::string_view name){std::string out="u_";for(unsigned char c:name){if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9'))out+=char(c);else{std::ostringstream hex;hex<<"_x"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c)<<'_';out+=hex.str();}}return out;}
bool matrix(Type type){return type==Type::RealMatrix||type==Type::PentarnionMatrix||type==Type::LogicalMatrix||type==Type::ElementMatrix||type==Type::ElementSeries||type==Type::RealSeries||type==Type::PentarnionSeries||type==Type::IntegerRange||type==Type::RealRange;}
std::filesystem::path utf8Path(std::string_view text){
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()),text.size()));
}
struct Unsupported {std::string text;SourceSpan span;};
struct Function {std::shared_ptr<const FunctionDefinition> definition;std::string source,name;};
struct Model {std::shared_ptr<const OdeDefinition> definition;std::string source,name;};
class Emitter {
    Target target_;Options options_;Result result_;std::ostringstream stream_;std::size_t line_=1,temporary_=0;int depth_=0;std::string source_;
    std::vector<Function> functions_;std::vector<Model> models_;std::set<const Program*> imports_;std::set<std::string> bound_;
    std::map<std::string,std::string> moduleAliases_;
    std::map<std::filesystem::path,std::string> csvAssets_;
    std::vector<File> dataFiles_;
    std::map<std::string,SourceSpan> literalStyleFiles_;
    std::optional<SourceSpan> dynamicStyleFiles_;
    mutable bool scipy_=false;
    bool leastSquares_=false;
    bool movies_=false;
    bool collectionsUsed_=false;
    bool fluxUsed_=false;
    std::size_t bundledStyles_=0;
    std::size_t dataBytes_=0;
    bool figures_=false,inModel_=false,quaternions_=false,optimization_=false,symbolicUsed_=false;const FunctionDefinition* activeFunction_=nullptr;
    bool python() const{return target_==Target::Python;}
    [[noreturn]] void unsupported(std::string text,SourceSpan span) const{throw Unsupported{std::move(text),span};}
    std::string q(std::string_view text) const {
        if(python())return quote(text);
        std::string out="'";for(char c:text){if(c=='\'')out+="''";else if(c=='\n'||c=='\r')unsupported("MATLAB export does not yet support multiline string literals.",{});else out+=c;}return out+'\'';
    }
    std::string list(const std::vector<std::string>& values,bool cells=false) const {std::string out=python()?"[":cells?"{":"[";for(std::size_t n=0;n<values.size();++n){if(n)out+=",";out+=values[n];}return out+(python()?"]":cells?"}":"]");}
    std::string helper(const std::string& name,const std::vector<std::string>& values) const {
        static const std::set<std::string> scipyHelpers{"scientific","optimize","graph","ode","masssolve",
            "ode_adjoint","hybrid","hybrid_adjoint","pde","pde_grid"};
        if(python()&&scipyHelpers.contains(name))scipy_=true;
        std::string out=python()?"p_"+name+"(":"penta_runtime("+q(name);for(std::size_t n=0;n<values.size();++n){if(n||!python())out+=",";out+=values[n];}return out+")";
    }
    std::string boolean(bool value)const{return python()?(value?"True":"False"):(value?"true":"false");}
    std::string call(const std::string& name,const std::vector<std::string>& args)const{std::vector<std::string> values{q(name)};values.insert(values.end(),args.begin(),args.end());return helper("call",values);}
    void emit(std::string text,SourceSpan span={}){const bool control=text=="end"||text=="else"||text=="try"||text.starts_with("catch ")||text.starts_with("function ")||text.starts_with("for ")||text.starts_with("if ")||text.starts_with("while ")||text.starts_with("%");stream_<<std::string(depth_*4,' ')<<text<<(python()||control?"\n":";\n");result_.sourceMap.push_back({python()?"exported.py":"exported.m",source_,line_,span});line_+=std::count(text.begin(),text.end(),'\n')+1;}
    std::string functionName(const std::shared_ptr<const FunctionDefinition>& function,SourceSpan span)const{for(const auto& entry:functions_)if(entry.definition==function)return entry.name;unsupported("The resolved function is outside the export bundle.",span);}
    std::shared_ptr<const FunctionDefinition> resolvedFunction(const Expr& value)const{
        for(const auto& entry:functions_)if(entry.definition==value.function)return entry.definition;
        std::string name=value.text,source=source_;
        if((value.kind==ExprKind::Invoke&&!value.children.empty())||value.kind==ExprKind::Member){
            const auto& handle=value.kind==ExprKind::Member?value:*value.children[0];name=handle.text;
            if(handle.kind==ExprKind::Member&&handle.children[0]->kind==ExprKind::Reference){const auto found=moduleAliases_.find(source_+"::"+handle.children[0]->text);if(found==moduleAliases_.end())return {};source=found->second;}
            else if(handle.kind!=ExprKind::FunctionHandle)return {};
        }
        for(const auto& entry:functions_)if(entry.source==source&&entry.definition->name==name&&!objectFunctions_.contains(entry.definition.get()))return entry.definition;
        return {};
    }
    std::string modelName(const std::shared_ptr<const OdeDefinition>& model,SourceSpan span)const{for(const auto& entry:models_)if(entry.definition==model)return entry.name;unsupported("The resolved ODE model is outside the export bundle.",span);}
    static bool quaternion(const std::shared_ptr<const ValueSchema>& schema){
        return schema&&schema->algebra&&schema->algebra->builtinKind()=="quaternion";
    }
    static bool algebraValue(Type type){
        return type==Type::Algebra||type==Type::Element||type==Type::ElementMatrix||type==Type::ElementSeries;
    }
#include "algebra_export.inc"
    static std::string exportKind(Type type,const std::shared_ptr<const ValueSchema>& schema={}){
        if(quaternion(schema)){
            if(type==Type::Element)return "quaternion";
            if(type==Type::ElementMatrix)return "quaternionmatrix";
        }
        if(const auto kind=tableKind(type,schema);!kind.empty())return kind;
        return std::string(typeName(type));
    }
    std::string cast(std::string value,Type type,const std::shared_ptr<const ValueSchema>& schema={})const{
        if(type==Type::Pentarnion||type==Type::PentarnionMatrix||
           ((type==Type::Element||type==Type::ElementMatrix)&&(quaternion(schema)||checkedTable(schema))))
            return helper("cast",{std::move(value),q(exportKind(type,schema))});
        return value;
    }
    static std::shared_ptr<const ValueSchema> statementSchema(const Statement& statement){
        if(statement.declaredSchema)return statement.declaredSchema;
        return statement.expression?statement.expression->schema:nullptr;
    }
    static std::size_t odeWidth(const OdeVariable& variable){
        if(variable.type==Type::Real)return 1;
        if(variable.type==Type::Pentarnion)return 5;
        if(variable.type==Type::Element){
            if(quaternion(variable.schema))return 4;
            if(const auto definition=checkedTable(variable.schema))return definition->dimension();
        }
        return 0;
    }
    std::string plotCall(const std::string& name,std::vector<std::string> args={})const{
        args.insert(args.begin(),q(name));
        return helper("plot_csv",args);
    }
    static const std::set<std::string>& figureCalls(){
        static const std::set<std::string> names{"hold","axis","xlim","ylim","zlim","grid","plotstyle","figcamera","legend","exportgraphics",
            "meshplot","loadplottemplate","writematrix","moviecreate","moviecapture","movieinfo","movieexport","movieclose","uicapabilities"};
        return names;
    }
    std::string portableFigureCall(const Expr& value){
        static const std::map<std::string,std::set<std::string>> supportedOptions{
            {"plotstyle",{"font_family","font_size","line_width","line_style","colors","legend_visible","context_visible","title_near_axes","equal","hold","grid_visible","legend_location","legend_box","color_limits","color_map"}},
            {"legend",{"location","position","columns","font_size","box"}},
            {"figcamera",{"azimuth","elevation"}},
            {"writematrix",{"header"}},
            {"moviecreate",{"fps","max_frames"}},
            {"movieexport",{"fps","format","width","height","overwrite","create_directory","max_seconds"}},
            {"exportgraphics",{"width_cm","height_cm","dpi","layout","overwrite","create_directory"}}
        };
        if(value.text=="exportgraphics"&&!value.children.empty()&&value.children[0]->kind==ExprKind::StringLiteral){
            auto extension=utf8Path(value.children[0]->text).extension().string();
            std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){
                return c>='A'&&c<='Z'?static_cast<char>(c-'A'+'a'):static_cast<char>(c);
            });
            if(extension!=".png"&&extension!=".svg"&&extension!=".pdf")
                unsupported("Portable exportgraphics requires a .png, .svg or .pdf filename.",value.children[0]->span);
        }
        std::vector<std::string> args;
        for(std::size_t i=0;i<value.children.size();++i){
            const auto& child=value.children[i];
            const bool isOptions=!(value.text=="movieexport"&&i==0);
            if(isOptions&&child->type==Type::Record&&child->schema&&supportedOptions.contains(value.text)){
                const auto rules=supportedOptions.find(value.text);
                for(const auto& field:child->schema->fields)
                    if(rules==supportedOptions.end()||!rules->second.contains(field.name))
                        unsupported("No portable "+value.text+" adapter for option "+field.name+".",child->span);
            }
            args.push_back(expression(child));
        }
        return plotCall(value.text,std::move(args));
    }
    void bundleStyles(){
        if(literalStyleFiles_.empty()&&!dynamicStyleFiles_)return;
        const auto errorSpan=dynamicStyleFiles_?*dynamicStyleFiles_:literalStyleFiles_.begin()->second;
        if(options_.sourceDirectory.empty())
            unsupported("Bundled plot styles require a known source directory.",errorSpan);
        std::error_code ec;
        const auto root=std::filesystem::canonical(options_.sourceDirectory,ec);
        if(ec)unsupported("Cannot resolve the source directory for plot styles.",errorSpan);
        auto assets=literalStyleFiles_;
        if(dynamicStyleFiles_){
            for(std::filesystem::directory_iterator files(root/"styles",ec),end;!ec&&files!=end;files.increment(ec)){
                if(files->path().extension()==".json"){
                    const auto utf8=files->path().filename().u8string();
                    assets.try_emplace("styles/"+std::string(utf8.begin(),utf8.end()),*dynamicStyleFiles_);
                    if(assets.size()>32)unsupported("A portable script can bundle up to 32 plot styles.",errorSpan);
                }
            }
            if(ec)unsupported("Dynamic plot style paths require a source styles directory.",errorSpan);
        }
        if(assets.size()>32)unsupported("A portable script can bundle up to 32 plot styles.",errorSpan);
        std::vector<std::string> names,files;
        for(const auto& [name,span]:assets){
            const auto relative=utf8Path(name);
            if(relative.has_root_path()||relative.extension()!=".json"||name.find('\0')!=std::string::npos)
                unsupported("Portable plot styles require a relative .json path.",span);
            const auto path=std::filesystem::canonical(root/relative,ec);
            if(ec)unsupported("Cannot locate plot style "+name+".",span);
            const auto inside=path.lexically_relative(root);
            if(inside.empty()||inside.has_root_path()||*inside.begin()==".."||
               !std::filesystem::is_regular_file(path,ec))
                unsupported("Bundled plot styles must be regular files within the source directory.",span);
            const auto bytes=std::filesystem::file_size(path,ec);
            if(ec||bytes==0||bytes>65536)unsupported("Each bundled plot style must be between 1 byte and 64 KiB.",span);
            std::ifstream input(path,std::ios::binary);
            std::string contents(static_cast<std::size_t>(bytes),'\0');
            if(!input.read(contents.data(),static_cast<std::streamsize>(contents.size()))||
               input.peek()!=std::char_traits<char>::eof()||input.bad())
                unsupported("Unable to read a stable plot style file.",span);
            const std::string output="plot-style-"+std::to_string(files.size()+1)+".json";
            names.push_back(q(name));files.push_back(q(output));
            dataFiles_.push_back({output,std::move(contents)});
        }
        bundledStyles_=files.size();
        emit(plotCall("style_assets",{list(names,true),list(files,true)}));
    }
    std::string bundleCsv(const Expr& value){
        const auto limit=std::size_t{8}*1024*1024;
        if(value.children.size()!=1||value.children[0]->kind!=ExprKind::StringLiteral)
            unsupported("Portable readmatrix requires a literal relative path to a numeric CSV.",value.span);
        const auto& spelling=value.children[0]->text;
        if(spelling.find('\0')!=std::string::npos)
            unsupported("A bundled CSV path cannot contain NUL.",value.span);
        const auto relative=utf8Path(spelling);
        if(relative.has_root_path()||relative.extension()!=".csv")
            unsupported("Portable readmatrix requires a relative .csv path.",value.span);
        if(options_.sourceDirectory.empty()||source_!=options_.sourceName)
            unsupported("Bundled CSV reads require a known entry-script directory.",value.span);
        std::error_code error;
        const auto root=std::filesystem::canonical(options_.sourceDirectory,error);
        if(error)unsupported("Cannot resolve the entry-script directory for CSV export.",value.span);
        const auto full=std::filesystem::canonical(root/relative,error);
        if(error)unsupported("Cannot find CSV input "+spelling+".",value.span);
        const auto inside=full.lexically_relative(root);
        if(inside.empty()||inside.has_root_path()||*inside.begin()==".."||
           !std::filesystem::is_regular_file(full,error))
            unsupported("Bundled CSV data must be a regular file within the entry-script folder.",value.span);
        if(const auto found=csvAssets_.find(full);found!=csvAssets_.end())return found->second;
        std::ifstream file(full,std::ios::binary);
        if(!file)unsupported("Cannot read CSV input "+spelling+".",value.span);
        std::string bytes;
        char buffer[8192];
        while(file){
            file.read(buffer,sizeof(buffer));
            const auto count=static_cast<std::size_t>(file.gcount());
            if(count>limit-dataBytes_-bytes.size())
                unsupported("Total bundled CSV input exceeds 8 MiB.",value.span);
            bytes.append(buffer,count);
        }
        if(!file.eof()||file.bad()||bytes.empty())
            unsupported("Cannot read complete numeric CSV input "+spelling+".",value.span);
        const auto name="data-"+std::to_string(dataFiles_.size()+1)+".csv";
        csvAssets_.emplace(full,name);
        dataBytes_+=bytes.size();
        dataFiles_.push_back({name,std::move(bytes)});
        return name;
    }
    std::string selectors(const std::string& base,const std::vector<ExprPtr>& arguments){std::vector<std::string> values;for(std::size_t n=0;n<arguments.size();++n)values.push_back(expression(arguments[n],base,n,arguments.size()));return list(values,true);}
    void validateAnalyticFunction(const std::shared_ptr<const FunctionDefinition>& definition){
        std::set<const FunctionDefinition*> inspected;std::function<void(const std::shared_ptr<const FunctionDefinition>&)> function;std::function<void(const ExprPtr&)> expr;std::function<void(const std::vector<Statement>&)> statements;
        expr=[&](const ExprPtr&pointer){if(!pointer)return;const auto&node=*pointer;if(node.type==Type::Complex||node.type==Type::Algebra||node.type==Type::Element||node.type==Type::ElementMatrix)unsupported("This target analytic callback adapter requires real/Pentarnion coefficient calculus.",node.span);if(node.kind==ExprKind::Binary&&(node.text=="\\"||((node.text=="/"||node.text=="./")&&(node.children[1]->type==Type::Pentarnion||node.children[1]->type==Type::PentarnionMatrix||(node.text=="/"&&matrix(node.children[1]->type))))))unsupported("Target analytic callbacks do not differentiate ordered/numerical equation-solver calls.",node.span);if(node.kind==ExprKind::Call||node.kind==ExprKind::Invoke){static const std::set<std::string> unavailable{"linsolve","solveleft","solveright","leftop","rightop","inv","det","complex"};if(unavailable.contains(node.text))unsupported("No validated target analytic derivative for call "+node.text+".",node.span);if(node.function)function(node.function);else if(node.schema&&node.schema->function)function(node.schema->function);}for(const auto&child:node.children)expr(child);};
        statements=[&](const std::vector<Statement>&body){for(const auto&statement:body){expr(statement.expression);for(const auto&argument:statement.arguments)expr(argument);statements(statement.body);statements(statement.alternative);}};
        function=[&](const std::shared_ptr<const FunctionDefinition>&f){if(!f)return;auto complete=f;for(const auto&entry:functions_)if(entry.definition->name==f->name&&!objectFunctions_.contains(entry.definition.get())&&!entry.definition->body.empty()&&(entry.source==source_||(f->origin&&entry.definition->origin&&f->origin->source==entry.definition->origin->source))){complete=entry.definition;break;}if(inspected.insert(complete.get()).second)statements(complete->body);};function(definition);
    }
    std::string scientific(const Expr& value){
        if(!options_.allowScientificAdapters)unsupported("Scientific solver export requires explicit --scientific-adapters opt-in and review of target algorithm mappings.",value.span);
        const bool curve=value.text=="curvefit";const std::size_t required=curve?4:2;if(value.children.size()!=required&&value.children.size()!=required+1)unsupported("Incorrect scientific target adapter argument count.",value.span);
        if(value.children[1]->type!=Type::Real&&value.children[1]->type!=Type::Integer&&value.children[1]->type!=Type::RealMatrix&&value.children[1]->type!=Type::Tuple&&value.children[1]->type!=Type::Pentarnion)
            unsupported("Target fitting requires real or Pentarnion scalar groups or a tuple of those groups.",value.children[1]->span);
        const auto& callable=value.children[0];const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;if(!function||!function->captureNames.empty())unsupported("Target fitting requires a resolved pure callback without captured values.",callable->span);validateAnalyticFunction(function);
        std::vector<std::string> names,kinds;
        for(const auto& parameter:function->parameters){
            if(parameter.type!=Type::Real&&parameter.type!=Type::Pentarnion)
                unsupported("Target fitting binds real or Pentarnion scalar groups.",parameter.span);
            names.push_back(q(parameter.name));kinds.push_back(q(typeName(parameter.type)));
        }
        if(curve&&(function->parameters.empty()||function->parameters.back().type!=Type::Real))
            unsupported("Curve fits require a real scalar independent variable.",callable->span);
        const auto allowedResult=[](Type t,const std::shared_ptr<const ValueSchema>&schema){return t==Type::Real||t==Type::Pentarnion||((t==Type::RealMatrix||t==Type::PentarnionMatrix)&&schema&&!schema->shape.empty());};if(function->results.empty()){if(!allowedResult(function->result,function->resultSchema))unsupported("Target fitting residuals require real/Pentarnion scalars or explicit fixed arrays.",function->span);}else for(std::size_t k=0;k<function->results.size();++k){const auto schema=function->resultSchema&&k<function->resultSchema->elements.size()?function->resultSchema->elements[k].schema:nullptr;if(!allowedResult(function->results[k],schema))unsupported("Target fitting tuple result has no checked coordinate layout.",function->span);}
        static const std::set<std::string> allowed{"parameters","method","loss","loss_scale","jacobian","weights","lower","upper","parameter_scale","max_iterations","max_evaluations","max_wall_seconds","ftol","gtol","xtol","covariance","noise_variance","threads","history_limit","observation_weights","coefficient_weights"};if(value.children.size()>required&&value.children.back()->schema)for(const auto& field:value.children.back()->schema->fields)if(!allowed.contains(field.name)||(!curve&&(field.name=="observation_weights"||field.name=="coefficient_weights")))unsupported("No target fitting mapping for option "+field.name+".",value.children.back()->span);
        std::vector<std::string> args{q(value.text)};for(const auto& child:value.children)args.push_back(expression(child));if(value.children.size()==required)args.push_back(helper("record",{list({},true),list({},true)}));args.push_back(list(names,true));args.push_back(list(kinds,true));return helper("scientific",args);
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
        if(value.text!="meshgrid"&&!options_.allowScientificAdapters)
            unsupported("Portable PDE export requires explicit --scientific-adapters opt-in.",value.span);
        if(value.text=="pdecoeff"||value.text=="pdeslice"||value.text=="meshgrid"){
            std::vector<std::string> args{q(value.text)};
            for(const auto& child:value.children)args.push_back(expression(child));
            return helper("pde",args);
        }
        const bool two=value.text=="pdesolve2";
        const std::size_t settingsPosition=two?4:3;
        const auto& callable=value.children[0];
        const auto function=callable->function?callable->function:callable->schema?callable->schema->function:nullptr;
        if(!function||!function->captureNames.empty()||function->parameters.size()<settingsPosition||
           (function->result!=Type::Real&&function->result!=Type::Pentarnion)||!function->results.empty())
            unsupported("PDE target reaction requires a closed real/Pentarnion scalar callback.",callable->span);
        std::vector<std::string> names,kinds;
        for(std::size_t n=0;n<function->parameters.size();++n){
            const auto& parameter=function->parameters[n];
            if((n==0&&parameter.type!=function->result)||(n>0&&n<settingsPosition&&parameter.type!=Type::Real)||
               (parameter.type!=Type::Real&&parameter.type!=Type::Pentarnion))
                unsupported("PDE target callback requires the state, time and spatial coordinates in order, then scalar real/Pentarnion parameters.",parameter.span);
            names.push_back(q(parameter.name));kinds.push_back(q(typeName(parameter.type)));
        }
        static const std::set<std::string> oneDimensional{"parameters","method","boundary","length","diffusion","t0","t1","time_step","sample_step","left","right","max_steps","max_reaction_evaluations","max_wall_seconds","threads","integrator"};
        static const std::set<std::string> twoDimensional{"parameters","boundary","length_x","length_y","diffusion","diffusion_x","diffusion_y","t0","t1","time_step","sample_step","boundary_value","max_steps","max_reaction_evaluations","max_wall_seconds","threads","integrator"};
        std::vector<std::string> args{q(value.text)};
        for(const auto& child:value.children)args.push_back(expression(child));
        if(value.children.size()==settingsPosition)args.push_back(helper("record",{list({},true),list({},true)}));
        else if(const auto& settings=value.children[settingsPosition];settings->schema)
            for(const auto& field:settings->schema->fields)
                if(!(two?twoDimensional:oneDimensional).contains(field.name))
                    unsupported("No portable PDE target mapping for option "+field.name+".",settings->span);
        args.push_back(list(names,true));args.push_back(list(kinds,true));
        return helper("pde",args);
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
    std::string ode(const Expr& value){
        const auto& model=*value.ode;
        std::map<std::string,ExprPtr> args;
        for(std::size_t n=0;n<value.children.size();++n)args[value.argumentNames[n]]=value.children[n];
        const auto method=args.find("method");
        const bool erk=method!=args.end()&&method->second->kind==ExprKind::StringLiteral&&method->second->text=="erk";
        if(erk&&!options_.allowScientificAdapters&&!(python()?options_.allowPythonBdfAdapter:options_.allowMatlabOde15sAdapter))
            unsupported("Explicit Runge–Kutta ODE export requires the target ODE or scientific adapters option.",value.span);
        if(!erk&&!(python()?options_.allowPythonBdfAdapter:options_.allowMatlabOde15sAdapter))
            unsupported("BDF ODE export requires explicit opt-in to the SciPy BDF or MATLAB ode15s adapter.",value.span);
        std::vector<std::string> names,widths,initial,parameters,settings;
        for(const auto& state:model.states){
            const auto width=odeWidth(state);
            if(!width)unsupported("ODE export supports real, Pentarnion and supported finite-dimensional algebra scalar groups.",state.span);
            if(state.type==Type::Element&&!erk)unsupported("Table-valued ODE export currently requires method=erk.",value.span);
            names.push_back(q(state.name));widths.push_back(std::to_string(width));
            initial.push_back(cast(expression(args.at(state.name)),state.type,state.schema));args.erase(state.name);
        }
        for(const auto& parameter:model.parameters){
            const auto width=odeWidth(parameter);
            if(!width)unsupported("ODE export supports real, Pentarnion and supported finite-dimensional algebra scalar parameters.",parameter.span);
            if(parameter.type==Type::Element&&!erk)unsupported("Table-valued ODE export currently requires method=erk.",value.span);
            parameters.push_back(cast(expression(args.at(parameter.name)),parameter.type,parameter.schema));
            args.erase(parameter.name);
        }
        const std::set<std::string> explicitOptions{"t0","t1","output_times","sample_step","method","rtol","atol","initial_step","max_step","events","event_direction","event_terminal"};
        const std::set<std::string> bdfOptions{"t0","t1","output_times","sample_step","method","jacobian","rtol","atol","events","event_direction","event_terminal","sensitivities","sensitivity_parameters","sensitivity_initial","sensitivity_method","sensitivity_error_control","mass","initial_step","max_step"};
        const auto& allowed=erk?explicitOptions:bdfOptions;
        for(const auto& [key,argument]:args){
            if(!allowed.contains(key))unsupported("No validated export mapping for ODE option "+key+".",argument->span);
            if((!erk&&key=="method"&&!(argument->kind==ExprKind::StringLiteral&&argument->text=="bdf"))||(key=="jacobian"&&!(argument->kind==ExprKind::StringLiteral&&argument->text=="analytic")))unsupported("This ODE target adapter requires explicit method=bdf and compiler-generated analytic Jacobians.",argument->span);
            if(key=="events"){const auto callback=argument->function?argument->function:argument->schema?argument->schema->function:nullptr;std::vector<Type> types{Type::Real};for(const auto&state:model.states)types.push_back(state.type);for(const auto&p:model.parameters)types.push_back(p.type);if(!callback||!callback->captureNames.empty()||callback->parameters.size()!=types.size())unsupported("Event target callback must be closed and match(time,states...,parameters...).",argument->span);for(std::size_t k=0;k<types.size();++k)if(callback->parameters[k].type!=types[k])unsupported("Event target callback coordinate types do not match the ODE.",argument->span);const auto outputs=callback->results.empty()?std::vector<Type>{callback->result}:callback->results;if(!std::all_of(outputs.begin(),outputs.end(),[](Type type){return type==Type::Real;}))unsupported("Target events require real scalar/tuple roots.",argument->span);}
            settings.push_back(q(key)+(python()?":":",")+expression(argument));
        }
        std::string config=python()?"{":"struct(";for(std::size_t n=0;n<settings.size();++n){if(n)config+=",";config+=settings[n];}config+=python()?"}":")";
        return helper("ode",{(python()?"":"@")+modelName(value.ode,value.span),list(names,true),list(widths),list(initial,true),list(parameters,true),config});
    }
#include "symbolic_export.inc"
#include "class_export.inc"
#include "signal_export.inc"
#include "collection_export.inc"
#include "flux_lanes_export.inc"
#include "flux_export.inc"
    std::string expression(const ExprPtr& pointer,const std::string& indexBase={},std::size_t axis=0,std::size_t total=0){
        if(!pointer)unsupported("Missing checked expression.",{});
        const auto& value=*pointer;
        if(const auto symbolic=symbolicExpression(value))return *symbolic;
        if(const auto exact=portableCollectionInteger(value))return *exact;
        if(algebraValue(value.type)&&!quaternion(value.schema)&&!checkedTable(value.schema))
            unsupported("This algebra exceeds the portable multiplication-table limits.",value.span);
        if(algebraValue(value.type)&&quaternion(value.schema))quaternions_=true;
        if(inModel_&&matrix(value.type))unsupported("Target ODE analytic AD currently supports scalar real/Pentarnion expressions; array subexpressions require a separate checked derivative adapter.",value.span);
        const auto sub=[&](std::size_t n){return expression(value.children.at(n),indexBase,axis,total);};
        switch(value.kind){
        case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:return value.text;
        case ExprKind::StringLiteral:if(!python()&&value.text.find_first_of("\n\r")!=std::string::npos)unsupported("MATLAB multiline string export is not supported.",value.span);return q(value.text);
        case ExprKind::Reference:
            if(value.type==Type::Pentarnion&&(value.text=="i"||value.text=="j"||value.text=="k"||value.text=="ell"))return helper("basis",{value.text=="i"?"1":value.text=="j"?"2":value.text=="k"?"3":"4"});
            if(value.type==Type::Function)if(const auto function=resolvedFunction(value))return (python()?"":"@")+functionName(function,value.span);
            if(value.type==Type::Algebra||value.type==Type::ArraySeries)
                unsupported("This algebra or array-state value has no portable runtime representation.",value.span);
            return scopedName(value.text);
        case ExprKind::Group:return "("+sub(0)+")";
        case ExprKind::Unary:
            if(python())return value.text=="+"?"(+"+sub(0)+")":value.text=="-"?"(-"+sub(0)+")":matrix(value.children[0]->type)?"np.logical_not("+sub(0)+")":"(not p_truth("+sub(0)+"))";
            return helper("unary",{q(value.text),sub(0)});
        case ExprKind::Binary:{
            const auto& left=value.children[0];
            const auto& right=value.children[1];
            if(!inModel_&&value.text=="\\"&&left->type==Type::Element&&checkedTable(left->schema))
                return call("solveleft",{sub(0),sub(1)});
            if(!inModel_&&value.text=="/"&&right->type==Type::Element&&checkedTable(right->schema))
                return call("solveright",{sub(1),sub(0)});
            if((value.text=="\\"&&(algebraValue(left->type)||algebraValue(right->type)))||
               ((value.text=="/"||value.text=="./")&&algebraValue(value.children[1]->type)))
                unsupported("Quaternion equation division requires a separate target adapter.",value.span);
            if(!inModel_&&value.text=="\\")return call("solveleft",{sub(0),sub(1)});
            if(!inModel_&&value.text=="/"&&value.children[1]->type==Type::Pentarnion)return call("solveright",{sub(1),sub(0)});
            if(value.text=="\\"||((value.text=="/"||value.text=="./")&&(value.children[1]->type==Type::Pentarnion||value.children[1]->type==Type::PentarnionMatrix||(value.text=="/"&&matrix(value.children[1]->type)))))unsupported("Equation division requires a validated target adapter.",value.span);
            if(value.text=="^"&&matrix(value.children[0]->type))unsupported("Matrix powers require a validated target adapter.",value.span);
            if((value.text=="^"||value.text==".^")&&(value.children[0]->type==Type::Pentarnion||value.children[0]->type==Type::PentarnionMatrix||value.children[0]->type==Type::Element||value.children[0]->type==Type::ElementMatrix)&&value.children[1]->kind!=ExprKind::IntegerLiteral)unsupported("Portable Pentarnion powers currently require a nonnegative integer literal.",value.span);
            if(value.text=="&&"||value.text=="||")return "("+helper("truth",{sub(0)})+(python()?(value.text=="&&"?" and ":" or "):value.text)+helper("truth",{sub(1)})+")";
            return helper("bin",{q(value.text=="~="?"!=":value.text),sub(0),sub(1),boolean(matrix(value.children[0]->type)),boolean(matrix(value.children[1]->type))});
        }
        case ExprKind::PentConstructor:{std::vector<std::string> args;for(std::size_t n=0;n<5;++n)args.push_back(sub(n));return python()?"Penta("+list(args)+")":helper("coefficients",args);}
        case ExprKind::MatrixLiteral:{std::vector<std::string> rows;std::size_t at=0;for(const auto width:value.rowWidths){std::vector<std::string> cells;for(std::size_t c=0;c<width;++c)cells.push_back(sub(at++));rows.push_back(list(cells,true));}return helper("mat",{list(rows,true)});}
        case ExprKind::Range:return helper("range",{sub(0),sub(1),sub(2)});
        case ExprKind::EndIndex:if(indexBase.empty())unsupported("end requires an exported index context.",value.span);return helper("end",{indexBase,std::to_string(axis),std::to_string(total)});
        case ExprKind::AllIndices:return python()?"None":q("all");
        case ExprKind::Index:{const auto base=sub(0);return helper("get",{base,selectors(base,{value.children.begin()+1,value.children.end()})});}
        case ExprKind::Transpose:return helper("transpose",{sub(0),boolean(value.text=="'")});
        case ExprKind::OdeSolve:return ode(value);
        case ExprKind::ErrorConstruct:return coreError(value);
        case ExprKind::ObjectFactoryCall:case ExprKind::ObjectConstruct:case ExprKind::ObjectMethodCall:return objectExpression(value);
        case ExprKind::FilesystemCall:case ExprKind::SerializationCall:case ExprKind::StringOperationCall:return coreExpression(value);
        case ExprKind::Member:
            if(value.children[0]->type==Type::Error)return coreErrorMember(value);
            if(value.children[0]->schema&&value.children[0]->schema->objectValue)return objectMember(value);
            if(value.children[0]->type==Type::Algebra&&checkedTable(value.schema))return tableBasis(value);
            if(value.children[0]->type==Type::Algebra&&quaternion(value.schema)){
                const auto& basis=value.schema->algebra->basis();
                const auto found=std::find(basis.begin(),basis.end(),value.text);
                if(found==basis.end())unsupported("Unknown quaternion basis component.",value.span);
                return helper("quaternion_basis",{std::to_string(found-basis.begin())});
            }
            if(value.type==Type::Function)if(const auto function=resolvedFunction(value))return (python()?"":"@")+functionName(function,value.span);
            if(value.children[0]->type!=Type::Solution&&value.children[0]->type!=Type::Record)unsupported("This member export requires a record or solution adapter.",value.span);
            return helper("member",{sub(0),q(value.text)});
        case ExprKind::FunctionHandle:return (python()?"":"@")+functionName(resolvedFunction(value),value.span);
        case ExprKind::TupleLiteral:{std::vector<std::string> values;for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return python()?"tuple("+list(values)+")":list(values,true);}
        case ExprKind::Lambda:{if(!value.function||value.function->body.size()!=1||value.function->body[0].kind!=StatementKind::Return)unsupported("Only a checked expression lambda has a portable adapter.",value.span);const auto&f=*value.function;std::string parameters;std::vector<std::string>kinds;for(const auto&p:f.parameters){if(!parameters.empty())parameters+=",";parameters+=identifier(p.name);kinds.push_back(q(exportKind(p.type,p.schema)));}const auto body=expression(f.body[0].expression);std::vector<std::string> captures;for(const auto&name:f.captureNames){if(!parameters.empty())parameters+=",";parameters+=identifier(name);captures.push_back(identifier(name));}return helper("closure",{python()?"lambda "+parameters+": "+body:"@("+parameters+")"+body,list(kinds,true),list(captures,true)});}
        case ExprKind::Call:case ExprKind::Invoke:{
            if(const auto function=resolvedFunction(value)){
                std::vector<std::string> args;const std::size_t start=value.kind==ExprKind::Invoke?1:0;
                std::vector<std::string> suppliedNames,parameterNames,parameterKinds,defaults;
                for(std::size_t n=start;n<value.children.size();++n){args.push_back(sub(n));suppliedNames.push_back(q(n<value.argumentNames.size()?value.argumentNames[n]:""));}
                for(std::size_t n=0;n<function->parameters.size();++n){parameterNames.push_back(q(function->parameters[n].name));parameterKinds.push_back(q(exportKind(function->parameters[n].type,function->parameters[n].schema)));defaults.push_back(n<function->parameterDefaults.size()&&function->parameterDefaults[n]?expression(function->parameterDefaults[n]):(python()?"None":"[]"));}
                return helper("invoke",{(python()?"":"@")+functionName(function,value.span),list(parameterNames,true),list(parameterKinds,true),list(suppliedNames,true),list(args,true),list(defaults,true)});
            }
            if(value.kind==ExprKind::Invoke){if(std::any_of(value.argumentNames.begin(),value.argumentNames.end(),[](const auto&name){return !name.empty();}))unsupported("Dynamic named/default callback export requires a statically resolved function signature.",value.span);std::string out=sub(0)+"(";for(std::size_t n=1;n<value.children.size();++n){if(n>1)out+=",";out+=sub(n);}return out+")";}
            if(value.function||bound_.contains(value.text)){if(std::any_of(value.argumentNames.begin(),value.argumentNames.end(),[](const auto&name){return !name.empty();}))unsupported("A dynamic callback requires normalized positional arguments in the target adapter.",value.span);std::string out=identifier(value.text)+"(";for(std::size_t n=0;n<value.children.size();++n){if(n)out+=",";out+=sub(n);}return out+")";}
            if((value.text=="element"||value.text=="algebra_basis")&&!value.children.empty()){
                if(const auto definition=checkedTable(value.children[0]->schema)){
                    std::vector<std::string> args{q(definition->hash())};
                    for(std::size_t i=1;i<value.children.size();++i)args.push_back(sub(i));
                    return helper(value.text=="element"?"table_element":"table_basis",args);
                }
            }
            if(const auto collections=portableCollection(value))return *collections;
            if(const auto mapped=coreBuiltin(value))return *mapped;
            if(const auto signal=portableSignal(value))return *signal;
            if(value.text=="readmatrix"||value.text=="csvread"){
                const auto& path=value.children.front();
                if(value.children.size()>1&&(value.children.size()>2||
                   value.children.back()->kind!=ExprKind::StringLiteral||!value.children.back()->text.empty()))
                    unsupported("Portable tables use numeric CSV. Sheet options and XLSX are unavailable.",value.span);
                if(path->kind==ExprKind::StringLiteral){
                    const auto relative=utf8Path(path->text);
                    if(relative.has_root_path()||relative.extension()!=".csv"||
                       path->text.find(':')!=std::string::npos||path->text.find(char(0))!=std::string::npos||
                       std::find(relative.begin(),relative.end(),"..")!=relative.end())
                        unsupported("Portable CSV reads require a relative .csv path inside the bundle.",path->span);
                    if(value.text=="readmatrix"&&value.children.size()==1&&source_==options_.sourceName&&
                       !options_.sourceDirectory.empty())
                        return plotCall("readmatrix",{q(bundleCsv(value))});
                }
                return plotCall("readmatrix",{expression(path)});
            }
            if(value.text=="csvwrite"){
                if(value.children.size()!=2)
                    unsupported("Portable csvwrite requires a path and real numeric data.",value.span);
                return plotCall("writematrix",{expression(value.children[1]),expression(value.children[0])});
            }
            if(figureCalls().contains(value.text))return portableFigureCall(value);
            if(value.text=="lsqfit"||value.text=="lsqnonlin"||value.text=="curvefit"){optimization_=true;return scientific(value);}
            if(value.text=="minimize"){optimization_=true;return scientificMinimize(value);}
            if(value.text=="pdeflux")return portableFlux(value);
            if(value.text=="pdesolve"||value.text=="pdesolve2"||value.text=="pdecoeff"||value.text=="pdeslice"||value.text=="meshgrid")return pde(value);
            if(value.text=="mechanics")return mechanics(value);
            if(value.text=="masssolve")return massSolve(value);
            if(value.text=="hybridsolve"||value.text=="hybridval"||value.text=="hybridadjoint")return hybrid(value);
            if(value.text=="odeadjoint")return adjoint(value);
            static const std::set<std::string> odeQueries{"odesens","odeevents","odestats","deval"};
            if(odeQueries.contains(value.text)){std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return helper("ode_query",values);}
            static const std::set<std::string> geometryCalls{"curvegeometry","surf","imagesc","contour","isosurface"};
            if(geometryCalls.contains(value.text)){std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return helper("geometry",values);}
            static const std::set<std::string> graphCalls{"graph","digraph","graphinfo","graphcomponents","components","shortestpath","spanningtree","toposort","centrality","graphlaplacian","graphadjacency","graphlayout","graphcycle","plotgraph"};
            if(graphCalls.contains(value.text)){if(!options_.allowScientificAdapters)unsupported("Graph target adapters require explicit --scientific-adapters opt-in.",value.span);std::vector<std::string> values{q(value.text)};for(std::size_t n=0;n<value.children.size();++n)values.push_back(sub(n));return helper("graph",values);}
            if(value.text=="options"){std::vector<std::string> fields,values;for(std::size_t n=0;n<value.children.size();++n){if(n>=value.argumentNames.size()||value.argumentNames[n].empty())unsupported("Portable records require checked named fields.",value.span);fields.push_back(q(value.argumentNames[n]));values.push_back(sub(n));}return helper("record",{list(fields,true),list(values,true)});}
            const std::set<std::string> supported{"sin","cos","exp","sinh","cosh","sqrt","log","log2","log10","acos","asinh","min","max","tan","tanh","abs","floor","ceil","assert","coeff","scalar","pure","conj","norm2","norm","algebra_norm","algebra_coefficients","algebra_leftop","algebra_rightop","reshape","zeros","ones","eye","linspace","size","numel","length","transpose","find","logical","diag","sum","mean","toc","commutator","associator","complex","realpart","imagpart","linsolve","solveleft","solveright","leftop","rightop","inv","det"};
            if(!supported.contains(value.text))unsupported("No validated export adapter for call "+value.text+".",value.span);
            if(std::any_of(value.children.begin(),value.children.end(),[](const auto& child){return algebraValue(child->type);})){
                static const std::set<std::string> quaternionCalls{"coeff","algebra_norm","norm2","conj","sin","cos","sinh","cosh","exp"};
                if(!quaternionCalls.contains(value.text)){
                    static const std::set<std::string> tableCalls{"algebra_coefficients","scalar","pure","commutator","associator","leftop","rightop","algebra_leftop","algebra_rightop","solveleft","solveright"};
                    if(!tableCalls.contains(value.text)||!std::any_of(value.children.begin(),value.children.end(),[](const auto& child){return bool(checkedTable(child->schema));}))
                        unsupported("No portable algebra target adapter for call "+value.text+".",value.span);
                }
                static const std::set<std::string> elementary{"sin","cos","exp","sinh","cosh"};
                if(elementary.contains(value.text)&&!value.children.empty())
                    if(const auto definition=checkedTable(value.children.front()->schema);definition&&definition->builtinKind()!="octonion")
                        unsupported("Whole-element elementary export currently maps Hamilton quaternions and octonions.",value.span);
            }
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
        if(symbolicStatement(statement))return;
        const auto expr=[&]{return expression(statement.expression);};std::vector<std::string> args;
        switch(statement.kind){
        case StatementKind::Directive:case StatementKind::Import:case StatementKind::FunctionDefinition:case StatementKind::OdeDefinition:case StatementKind::ObjectDefinition:return;
        case StatementKind::ObjectFieldAssignment:objectAssignment(statement);return;
        case StatementKind::TryCatch:coreTry(statement);return;
        case StatementKind::Throw:coreThrow(statement);return;
        case StatementKind::Declaration:case StatementKind::Assignment:
            if(statement.declaredType==Type::Algebra){
                if((!quaternion(statement.declaredSchema)&&!checkedTable(statement.declaredSchema))||
                   statement.kind!=StatementKind::Declaration||!statement.expression||
                   statement.expression->kind!=ExprKind::Call||
                   (statement.expression->text!="builtin_algebra"&&statement.expression->text!="import_algebra"))
                    unsupported("This algebra declaration has no resolved portable multiplication table.",statement.span);
                quaternions_=quaternions_||quaternion(statement.declaredSchema);
                return;
            }
            if(algebraValue(statement.declaredType)&&!quaternion(statementSchema(statement))&&!checkedTable(statementSchema(statement)))
                unsupported("This algebra declaration requires a separate multiplication-table export adapter.",statement.span);
            emit(scopedName(statement.name)+" = "+cast(expr(),statement.declaredType,statementSchema(statement)),statement.span);bound_.insert(statement.name);return;
        case StatementKind::IndexedAssignment:{const auto base=identifier(statement.name);emit(base+" = "+helper("set",{base,selectors(base,statement.arguments),expr()}),statement.span);return;}
        case StatementKind::Expression:emit(expr(),statement.span);return;
        case StatementKind::Destructure:{const auto values="p_tuple_"+std::to_string(temporary_++);emit(values+" = "+expr(),statement.span);for(std::size_t n=0;n<statement.names.size();++n)if(statement.names[n]!="_"){emit(identifier(statement.names[n])+" = "+(python()?values+"["+std::to_string(n)+"]":values+"{"+std::to_string(n+1)+"}"),statement.span);bound_.insert(statement.names[n]);}return;}
        case StatementKind::Display:for(const auto& arg:statement.arguments)args.push_back(expression(arg));emit(call("display",args),statement.span);return;
        case StatementKind::Clear:{std::vector<std::string> names=statement.names;if(names.empty())names={bound_.begin(),bound_.end()};for(const auto& name:names)if(bound_.contains(name)){emit((python()?"del ":"clear ")+identifier(name),statement.span);bound_.erase(name);}return;}
        case StatementKind::ClearConsole:emit(python()?"# clc: transcript clearing is not meaningful in a standalone export":"% clc: transcript clearing is not meaningful in a standalone export",statement.span);return;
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
        case StatementKind::Return:{std::string output=statement.expression?expr():(python()?"None":"[]");if(activeFunction_&&statement.expression){if(activeFunction_->results.size()>1&&statement.expression->kind==ExprKind::TupleLiteral){std::vector<std::string> values;for(std::size_t k=0;k<activeFunction_->results.size();++k)values.push_back(cast(expression(statement.expression->children[k]),activeFunction_->results[k]));output=python()?"tuple("+list(values)+")":list(values,true);}else output=cast(output,activeFunction_->result,activeFunction_->resultSchema);}emit(python()?"return "+output:(statement.expression?"p_result = "+output+"; return":"return"),statement.span);return;}
        case StatementKind::Tic:emit(call("tic",{}),statement.span);return;
        case StatementKind::Toc:emit(call("display",{call("toc",{})}),statement.span);return;
        case StatementKind::Figure:{
            const std::string missing=python()?"None":"[]";
            emit(plotCall("figure",{statement.expression?expr():missing,statement.figureName?q(*statement.figureName):missing,
                statement.numberTitle?boolean(*statement.numberTitle):missing}),statement.span);return;
        }
        case StatementKind::Subplot:
            for(const auto& a:statement.arguments)args.push_back(expression(a));
            emit(plotCall("subplot",args),statement.span);return;
        case StatementKind::Plot:{
            for(const auto& a:statement.arguments)args.push_back(expression(a));
            if(statement.axes[0]<0)emit(plotCall("plot",{std::to_string(statement.dimensions),
                list({std::to_string(statement.axes[0]),std::to_string(statement.axes[1]),std::to_string(statement.axes[2])}),list(args,true)}),statement.span);
            else if(python())emit("p_plot("+std::to_string(statement.dimensions)+","+list({std::to_string(statement.axes[0]),std::to_string(statement.axes[1]),std::to_string(statement.axes[2])})+","+list(args)+")",statement.span);
            else {emit("hold on",statement.span);for(const auto& a:args){std::vector<std::string> coords;for(int axis=0;axis<statement.dimensions;++axis)coords.push_back(call("coeff",{a,std::to_string(statement.axes[axis])}));std::string text=statement.dimensions==2?"quiver(0,0,":"quiver3(0,0,0,";for(std::size_t n=0;n<coords.size();++n){if(n)text+=",";text+=coords[n];}emit(text+",0)",statement.span);}emit("hold off",statement.span);}return;
        }
        case StatementKind::SetTitle:case StatementKind::SetXLabel:case StatementKind::SetYLabel:case StatementKind::SetZLabel:case StatementKind::SetCaption:{
            const std::string name=statement.kind==StatementKind::SetTitle?"title":statement.kind==StatementKind::SetXLabel?"xlabel":
                statement.kind==StatementKind::SetYLabel?"ylabel":statement.kind==StatementKind::SetZLabel?"zlabel":"caption";
            args.push_back(q(statement.text));
            if(statement.expression)args.push_back(expr());
            emit(plotCall(name,args),statement.span);return;
        }
        case StatementKind::CloseAllFigures:emit(python()?"plt.close('all')":"close all",statement.span);return;
        case StatementKind::CloseFigure:emit((python()?"plt.close(":"close(")+expr()+")",statement.span);return;
        case StatementKind::ClearFigure:emit(python()?"plt.clf()":"clf",statement.span);return;
        default:unsupported("This Studio statement has no validated portable export adapter.",statement.span);
        }
    }
    void collect(const std::vector<Statement>& statements,const std::string& source,
                 std::optional<SourceSpan> importSite={}){
        const auto observe=[&](const auto& self,const ExprPtr& expression)->void{
            if(!expression)return;
            if(expression->kind==ExprKind::Call){
                const auto& keyword=expression->text;
                static const std::set<std::string> geometry{"surf","imagesc","contour","isosurface","plotgraph"};
                if(geometry.contains(keyword)||(keyword!="writematrix"&&figureCalls().contains(keyword)))figures_=true;
                static const std::set<std::string> scipyCalls{"odesolve","odemasssolve","odeadjoint_cost","hybridsolve","hybridadjoint_cost",
                    "lsqfit","lsqnonlin","curvefit","minimize","pdesolve","pdeimplicit","graph","digraph","graphcreate"};
                if(scipyCalls.contains(keyword))scipy_=true;
                if(keyword=="lsqfit"||keyword=="lsqnonlin"||keyword=="curvefit")leastSquares_=true;
                if(keyword=="loadplottemplate"&&!expression->children.empty()){
                    const auto& file=*expression->children.front();
                    if(file.kind==ExprKind::StringLiteral)literalStyleFiles_.try_emplace(file.text,file.span);
                    else dynamicStyleFiles_=file.span;
                }
                if(keyword=="movieexport")movies_=true;
            }
            for(const auto& child:expression->children)self(self,child);
        };
        for(const auto& statement:statements){
            if(statement.kind==StatementKind::Declaration)rememberTable(statement.declaredSchema);
            if(statement.kind==StatementKind::ObjectDefinition)collectClass(statement,source,importSite);
            if(statement.extensionManifest)
                unsupported("Studio native extension imports require the Studio extension host.",
                            importSite.value_or(statement.span));
            observe(observe,statement.expression);
            for(const auto& argument:statement.arguments)observe(observe,argument);
            if(statement.kind==StatementKind::Figure||statement.kind==StatementKind::Plot||statement.kind==StatementKind::Subplot||statement.kind==StatementKind::CloseAllFigures||statement.kind==StatementKind::CloseFigure||statement.kind==StatementKind::ClearFigure||statement.kind==StatementKind::SetTitle||statement.kind==StatementKind::SetXLabel||statement.kind==StatementKind::SetYLabel||statement.kind==StatementKind::SetZLabel||statement.kind==StatementKind::SetCaption)figures_=true;
            if(statement.kind==StatementKind::Import&&statement.module){
                moduleAliases_[source+"::"+statement.name]=statement.moduleId;
                if(imports_.insert(statement.module.get()).second)
                    collect(statement.module->statements,statement.moduleId,importSite.value_or(statement.span));
            }
            if(statement.function&&std::none_of(functions_.begin(),functions_.end(),[&](const auto& f){return f.definition==statement.function;})){
                functions_.push_back({statement.function,source,"p_function_"+std::to_string(functions_.size())+"_"+identifier(statement.function->name)});
                collect(statement.function->body,source,importSite);
            }
            if(statement.ode&&statement.kind==StatementKind::OdeDefinition)models_.push_back({statement.ode,source,"p_model_"+std::to_string(models_.size())});
            collect(statement.body,source,importSite);
            collect(statement.alternative,source,importSite);
        }
    }
    bool capturesAreStatic(const FunctionDefinition& function)const{
        if(function.captureNames.empty())return true;
        const std::set<std::string> captures(function.captureNames.begin(),function.captureNames.end());
        const auto expr=[&](const auto& self,const ExprPtr& value)->bool{
            if(!value)return true;
            if(value->kind==ExprKind::Reference&&captures.contains(value->text))return false;
            if(value->kind==ExprKind::Member&&!value->children.empty()&&value->children[0]->type==Type::Algebra&&
                (quaternion(value->schema)||checkedTable(value->schema)))return true;
            return std::all_of(value->children.begin(),value->children.end(),[&](const auto& item){return self(self,item);});
        };
        const auto blockIsStatic=[&](const auto& self,const std::vector<Statement>& body)->bool{
            for(const auto& statement:body){
                if(!expr(expr,statement.expression)||!std::all_of(statement.arguments.begin(),statement.arguments.end(),
                      [&](const auto& value){return expr(expr,value);})||
                   !self(self,statement.body)||!self(self,statement.alternative))return false;
            }
            return true;
        };
        return blockIsStatic(blockIsStatic,function.body);
    }
    void functions(){
        for(const auto& entry:functions_){source_=entry.source;const auto& f=*entry.definition;if(!capturesAreStatic(f))unsupported("Captured runtime values require an explicit closure adapter; compile-time algebra basis references are portable.",f.span);
            std::string signature;for(const auto& parameter:f.parameters){if(!signature.empty())signature+=",";signature+=identifier(parameter.name);}
            emit(python()?"def "+entry.name+"("+signature+"):":"function p_result = "+entry.name+"("+signature+")",f.span);++depth_;bound_.clear();for(const auto& parameter:f.parameters)bound_.insert(parameter.name);if(f.body.empty()&&python())emit("pass");if(!python()&&f.result==Type::Void)emit("p_result = []",f.span);activeFunction_=&f;block(f.body);activeFunction_=nullptr;--depth_;if(!python())emit("end");
        }
        for(const auto& entry:models_){source_=entry.source;const auto& m=*entry.definition;emit(python()?"def "+entry.name+"(p_time,p_state,p_parameters):":"function p_result = "+entry.name+"(p_time,p_state,p_parameters)",m.span);++depth_;emit(identifier(m.timeName)+" = p_time",m.span);std::size_t offset=0;
            for(const auto& state:m.states){
                const auto width=odeWidth(state);
                if(!width)unsupported("ODE state export requires a supported scalar coefficient layout.",state.span);
                std::string initial;
                if(state.type==Type::Element&&checkedTable(state.schema)){
                    const auto last=std::to_string(offset+width);
                    const auto coordinates=python()?"p_state["+std::to_string(offset)+":"+last+"]":
                        "reshape(p_state("+std::to_string(offset+1)+":"+last+"),1,[])";
                    initial=tableScalar(*checkedTable(state.schema),coordinates);
                }
                else if(width==1)initial=python()?"p_state["+std::to_string(offset)+"]":"p_state("+std::to_string(offset+1)+")";
                else if(python()){
                    const std::string constructor=width==4?"Quaternion":"Penta";
                    initial=constructor+"(p_state["+std::to_string(offset)+":"+std::to_string(offset+width)+"])";
                }else{
                    const auto row="reshape(p_state("+std::to_string(offset+1)+":"+std::to_string(offset+width)+"),1,"+std::to_string(width)+")";
                    initial=width==4?helper("quaternion",{row}):"struct('c',"+row+")";
                }
                emit(identifier(state.name)+" = "+initial,state.span);offset+=width;
            }
            for(std::size_t n=0;n<m.parameters.size();++n){
                if(!odeWidth(m.parameters[n]))unsupported("ODE parameter export requires a supported scalar coefficient layout.",m.parameters[n].span);
                emit(identifier(m.parameters[n].name)+" = p_parameters"+(python()?"["+std::to_string(n)+"]":"{"+std::to_string(n+1)+"}"),m.parameters[n].span);
            }
            std::vector<std::string> derivatives;
            inModel_=true;
            for(std::size_t n=0;n<m.derivatives.size();++n)
                derivatives.push_back(cast(expression(m.derivatives[n]),m.states[n].type,m.states[n].schema));
            inModel_=false;
            emit((python()?"return ":"p_result = ")+helper("pack",{list(derivatives,true)}),m.span);--depth_;if(!python())emit("end");
        }
    }
    void addRuntimeNotices(){
        result_.files.push_back({"PENTARNION-RUNTIME-LICENSE.txt",licence_text::apache});
        result_.files.push_back({"PENTARNION-RUNTIME-NOTICE.txt",licence_text::notice});
        result_.files.push_back({"PENTARNION-RUNTIME-README.txt",
            "Pentarnion Studio runtime companions\n\n"
            "The included first-party penta runtime/helper files are provided under\n"
            "Apache-2.0. Retain the accompanying full licence and attribution notice.\n"
            "This notice does not assign a licence to your own model, input data or\n"
            "generated application statements. Third-party libraries and MATLAB/Python\n"
            "dependencies retain their own terms.\n"
            "Source and build information: https://github.com/poshtkohi/pentarnion-studio\n"});
    }
    void addPythonDependencies(){
        std::string requirements="# Use Python 3.10 or later.\n"
            "# Install: python -m pip install -r requirements.txt\n"
            "# Run: python exported.py\n"
            "numpy\n";
        std::string notices="Python dependencies\n\n"
            "Install the packages listed in requirements.txt using your Python environment.\n"
            "Each package supplies its applicable licence and attribution notices.\n\n"
            "NumPy: https://pypi.org/project/numpy/\n";
        if(scipy_){
            requirements+=leastSquares_?"scipy>=1.16\n":"scipy>=1.14\n";
            notices+="SciPy: https://pypi.org/project/scipy/\n";
        }
        if(figures_){requirements+="matplotlib\n";notices+="Matplotlib: https://pypi.org/project/matplotlib/\n";}
        if(symbolicUsed_){requirements+="sympy\n";notices+="SymPy: https://pypi.org/project/sympy/\n";}
        if(movies_){
            requirements+="imageio-ffmpeg\n";
            notices+="imageio-ffmpeg: https://pypi.org/project/imageio-ffmpeg/\n"
                "FFmpeg: https://ffmpeg.org/legal.html\n";
        }
        result_.files.push_back({"requirements.txt",std::move(requirements)});
        result_.files.push_back({"PYTHON-DEPENDENCY-NOTICES.txt",std::move(notices)});
    }
public:
    Emitter(Target target,Options options):target_(target),options_(std::move(options)),source_(options_.sourceName){}
    Result run(const AnalysisResult& checked){
        try{
            collect(checked.program.statements,source_);
            emit(python()?"# Exported from checked Pentarnion AST; explicit operand order retained.":"% Exported from checked Pentarnion AST; explicit operand order retained.");
            if(python()){emit("import penta_export_runtime as p_runtime");emit("from penta_export_runtime import *");if(figures_)emit("import matplotlib.pyplot as plt");}
            std::ostringstream gamma;gamma<<std::setprecision(17)<<checked.program.gamma;emit(python()?"p_runtime.GAMMA = "+gamma.str():helper("init",{gamma.str()}));
            emitTableRegistration();
            emit(plotCall("root",{python()?"__file__":"mfilename('fullpath')"}));
            bundleStyles();
            emit(core("root",{python()?"__file__":"mfilename('fullpath')"}));
            prepareFluxBatches();
            if(python()){functions();emitFluxBatches();}
            source_=options_.sourceName;bound_.clear();block(checked.program.statements);
            if(!python()){functions();emitFluxBatches();}
            if(python()&&figures_)emit("if __name__ == '__main__': plt.show()");
            result_.files.push_back({python()?"exported.py":"exported.m",stream_.str()});result_.files.push_back({python()?"penta_export_runtime.py":"penta_runtime.m",python()?pythonRuntime:matlabRuntime});
            if(!python()&&(!models_.empty()||options_.allowScientificAdapters))result_.files.push_back({"penta_dual.m",matlabDual});
            for(auto& file:dataFiles_)result_.files.push_back(std::move(file));
            addRuntimeNotices();
            if(python())addPythonDependencies();
        }catch(const Unsupported& error){result_.diagnostics.push_back({Severity::Error,"X1601",error.text,error.span});result_.files.clear();result_.sourceMap.clear();}
        std::vector<std::string> dependencies;
        if(python()){
            dependencies={q("Python 3.10+"),q("NumPy")};
            if(figures_)dependencies.push_back(q("Matplotlib"));
            if(scipy_)dependencies.push_back(q(leastSquares_?"SciPy 1.16+":"SciPy 1.14+"));
            if(symbolicUsed_)dependencies.push_back(q("SymPy"));
            if(movies_)dependencies.push_back(q("FFmpeg with an H.264 encoder (system or imageio-ffmpeg)"));
        }else{
            dependencies={quote("MATLAB with script local functions")};
            if(optimization_)dependencies.push_back(quote("Optimization Toolbox"));
            if(symbolicUsed_)dependencies.push_back(quote("Symbolic Math Toolbox"));
            if(movies_)dependencies.push_back(quote("VideoWriter with MPEG-4 support for MP4"));
        }
        std::ostringstream report;
        report<<"{\n  \"schema\":1,\n  \"source\":"<<quote(options_.sourceName)
            <<",\n  \"target\":"<<quote(python()?"python":"matlab")
            <<",\n  \"supported\":"<<(result_.diagnostics.empty()?"true":"false")
            <<",\n  \"algebra\":\"A_gamma_v1\",\n  \"quaternion_support_used\":"<<(quaternions_?"true":"false")
            <<",\n  \"embedded_multiplication_tables\":"<<exportedTables_.size()
            <<",\n  \"exact_symbolic_support_used\":"<<(symbolicUsed_?"true":"false")
            <<",\n  \"value_class_support_used\":"<<(!objectTypes_.empty()?"true":"false")
            <<",\n  \"collection_support_used\":"<<(collectionsUsed_?"true":"false")
            <<",\n  \"bundled_plot_styles\":"<<bundledStyles_
            <<",\n  \"conservative_pde_mapping\":"<<quote(fluxUsed_?
                "Periodic uniform line or rectangular grid, Rusanov flux, piecewise-constant Euler or MC-limited SSPRK2, complete checked real and algebra fields, requested samples and conservation diagnostics. Supported callbacks can batch independent flux evaluations. Execution is serial.":
                "No conservative PDE used")
            <<",\n  \"bundled_csv_files\":"<<csvAssets_.size()
            <<",\n  \"gamma\":"<<std::setprecision(17)<<checked.program.gamma
            <<",\n  \"runtime_delivery\":\"Includes the editable Python or MATLAB runtime and its licence notices.\""
            <<",\n  \"integer_policy\":\"portable subset; exact int64 overflow parity not guaranteed\""
            <<",\n  \"numeric_policy\":\"binary64 target operations; Studio extended-accumulator overflow checks are not reproduced\""
            <<",\n  \"dependencies\":"<<'[';
        for(std::size_t i=0;i<dependencies.size();++i){if(i)report<<',';report<<dependencies[i];}
        report<<']'
            <<",\n  \"solver_mapping\":"<<quote(python()&&options_.allowPythonBdfAdapter?"Explicit opt-in: CVODE BDF -> scipy.integrate.solve_ivp BDF; generated AD1/AD2 analytic Jacobians, localized events, complete scalar real/Pentarnion trajectory sensitivities, independent adaptive trajectories. With scientific opt-in: regular state/time mass, hybrid indexed priority resets/saltation and actual continuous reverse cost adjoints using retained adaptive dense output.":!python()&&options_.allowMatlabOde15sAdapter?"Explicit opt-in: CVODE BDF -> MATLAB ode15s with BDF on; bundled AD1/AD2 analytic Jacobians, localized events and complete scalar real/Pentarnion trajectory sensitivities. With scientific opt-in: regular state/time mass, hybrid indexed priority resets/saltation and actual continuous reverse cost adjoints using retained adaptive dense output. Target adaptive and stopping policies differ.":"No BDF solver mapping enabled")
            <<",\n  \"explicit_runge_kutta_mapping\":"<<quote(!options_.allowScientificAdapters?"No explicit Runge-Kutta mapping enabled":
                python()?"ARKODE ERK -> SciPy RK45 on explicit output grids; real, Pentarnion and supported finite-dimensional scalar groups. The adapter uses its own adaptive steps and dense interpolant.":
                         "ARKODE ERK -> MATLAB ode45 on explicit output grids; real, Pentarnion and supported finite-dimensional scalar groups. The adapter uses its own adaptive steps and dense interpolant.")
            <<",\n  \"scientific_mapping\":"<<quote(!options_.allowScientificAdapters?"No scientific solver mapping enabled":python()?"Explicit fitting: Ceres LM -> SciPy least_squares TRF; dogleg -> dogbox. NLopt lbfgs/nelder_mead/slsqp/cobyla/bobyqa/direct -> SciPy L-BFGS-B/Nelder-Mead/SLSQP/COBYLA/COBYQA/DIRECT. Scalar real or Pentarnion unknown groups, target analytic AD or selected finite differences, robust losses/bounds/scales. Target iteration and stopping policies differ.":"Explicit fitting: Ceres LM -> MATLAB lsqnonlin LM without bounds, otherwise trust-region-reflective; dogleg -> trust-region-reflective. NLopt lbfgs -> fminunc quasi-newton or bounded fmincon interior-point; slsqp -> fmincon SQP; unbounded nelder_mead -> fminsearch. Real or Pentarnion fitting unknowns use bundled target AD or selected finite differences. Target iteration and stopping policies differ.")
            <<",\n  \"graph_mapping\":"<<quote(options_.allowScientificAdapters?"Checked real weighted directed/undirected multigraphs, complete edge IDs, loops, components, paths, cycle/forest/topological analysis, centralities, dense matrices, circular layouts and plotting. Canonical component labels; equal-cost path/tree choices may differ from Boost. MATLAB Dijkstra uses a bounded linear scan; Python uses a heap. Portable operation work allowance20million; dense matrices<=1million entries. No Studio worker scheduling.":"No graph mapping enabled")
            <<",\n  \"pde_mapping\":"<<quote(options_.allowScientificAdapters?"Real/Pentarnion 1D finite differences or P1 consistent-mass FEM, and structured 2D finite differences. RK4 or IMEX Euler with constant diffusion (axis-dependent in 2D) and periodic, constant Dirichlet or homogeneous Neumann boundaries. Target sparseLU factors and serial callback scheduling, complete coefficient fields. No adaptive2D/3D FEM, PETSc, native cache or native-operation quota mapping.":"No PDE mapping enabled")
            <<",\n  \"mechanics_mapping\":"<<quote(options_.allowScientificAdapters?"Real scalar coordinate groups: Newton RK4/position-force Verlet; Lagrangian RK4 with generated regular velocity-Hessian mass solve; Hamiltonian RK4/implicit midpoint with generated Hessian Newton matrix. Complete q/v/p, defined energy and retained-sample work diagnostics. Constraint/generalized-force/unit-aware and generic/fixed-array coordinate target mechanics remain unsupported.":"No mechanics mapping enabled")
            <<",\n  \"symbolic_mapping\":"<<quote(symbolicUsed_?"Exact rational symbolic expressions and bounded Hamilton identity checks retain proof operands. Unsupported or undecidable identities cannot be reported as proved.":"No symbolic operations used")
            <<",\n  \"geometry_mapping\":\"Sampled curve estimates retain their discrete tangent/curvature formulas. Surf/imagesc/contour/isosurface map to target graphics; Python isosurface uses bounded marching tetrahedra, MATLAB its isosurface routine. Triangulations, contour interpolation, image shading and camera state can differ. No intrinsic geometry/atlas/chart/field differential-operator target adapter.\""
            <<",\n  \"limitations\":\"No native-cache/MEX reuse, shared Studio CPU scheduling, GPU/MPI mapping, GUI dock/tile mapping, captured named functions, arbitrary fixed-array/tensor ODE states, singular/general DAE or advanced solver adapters beyond the documented BDF subset, or arbitrary language import. Target hybrid max_bytes bounds retained numeric results; target solver dense storage/object overhead differs. Reverse gradients are continuous-adjoint approximations, not exact discrete adaptive-step derivatives. Unsupported AST nodes fail export. Target arithmetic is binary64, not Studio long-double accumulators.\"\n}\n";
        result_.compatibilityReport=report.str();
        if(result_.diagnostics.empty()){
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
