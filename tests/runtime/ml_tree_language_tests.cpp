#include "runtime/interpreter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using penta::runtime::ExecutionResult;

struct Node { int token, left=0, right=0; };
using Sample=std::vector<Node>;

constexpr auto encoder = R"P(
function mltensor tree_compose(mltensor h,mltensor h0,mltensor lhs,mltensor rhs,
        mltensor branch_mask,mltensor weight_l,mltensor weight_r,mltensor node_bias) {
    mltensor lc=mlpagematmul(mlpagematmul(lhs,h),weight_l);
    mltensor rc=mlpagematmul(mlpagematmul(rhs,h),weight_r);
    return h0+mlmul(branch_mask,mltanh(lc+rc+node_bias));
}
function mltensor tree_score(mltensor tokens,mltensor lhs,mltensor rhs,
        mltensor branch_mask,mltensor selector,mltensor embedding,
        mltensor weight_l,mltensor weight_r,mltensor node_bias,mltensor readout) {
    mltensor h0=mlpagematmul(tokens,embedding);
    mltensor h1=tree_compose(h0,h0,lhs,rhs,branch_mask,weight_l,weight_r,node_bias);
    mltensor h2=tree_compose(h1,h0,lhs,rhs,branch_mask,weight_l,weight_r,node_bias);
    return mlpagematmul(mlpagematmul(selector,h2),readout);
}
function mltensor tree_loss(mltensor tokens,mltensor lhs,mltensor rhs,
        mltensor branch_mask,mltensor selector,mltensor embedding,
        mltensor weight_l,mltensor weight_r,mltensor node_bias,mltensor readout) {
    return mlsum(tree_score(tokens,lhs,rhs,branch_mask,selector,embedding,weight_l,weight_r,node_bias,readout));
}
)P";

template<class T> std::string value(T number) {
    std::ostringstream out;
    out.precision(17);
    out << number;
    return out.str();
}

std::string vector(const std::vector<int>& entries) {
    std::ostringstream out;
    out << '[';
    for(std::size_t i=0;i<entries.size();++i){
        if(i)out << ',';
        out << entries[i];
    }
    out << ']';
    return out.str();
}

std::string makePlan(std::span<const Sample> samples) {
    std::vector<int> kinds,left,right,tokens,starts{1},roots,coefficients,terms{1};
    for(const auto& sample:samples){
        const auto offset=static_cast<int>(kinds.size());
        for(const auto& node:sample){
            kinds.push_back(node.token?1:2);
            left.push_back(node.left?offset+node.left:0);
            right.push_back(node.right?offset+node.right:0);
            tokens.push_back(node.token);
        }
        roots.push_back(static_cast<int>(kinds.size()));
        coefficients.push_back(1);
        starts.push_back(static_cast<int>(kinds.size())+1);
        terms.push_back(static_cast<int>(roots.size())+1);
    }
    return "mltreeplan("+vector(kinds)+","+vector(left)+","+vector(right)+","+vector(tokens)+","+
        vector(starts)+","+vector(roots)+","+vector(coefficients)+","+vector(terms)+
        ",options(width=5,depth=2,vocabulary=3))";
}

std::string mlImport(std::string_view value,std::string_view dtype) {
    return "mltensor("+std::string(value)+",options(device=study_device,dtype=\""+std::string(dtype)+"\"))";
}

std::string forest(const std::string& plan,std::string_view dtype) {
    return "record packed="+plan+";\n"+
        "mltensor lookups="+mlImport("packed.tokens",dtype)+";\n"+
        "mltensor left_maps="+mlImport("packed.left",dtype)+";\n"+
        "mltensor right_maps="+mlImport("packed.right",dtype)+";\n"+
        "mltensor branch_rows="+mlImport("packed.branches",dtype)+";\n"+
        "mltensor selectors="+mlImport("packed.roots",dtype)+";\n";
}

void report(const ExecutionResult& result) {
    for(const auto& item:result.analysis.diagnostics)std::cerr << item.code << ": " << item.message << '\n';
    for(const auto& item:result.runtimeDiagnostics)std::cerr << item.code << ": " << item.message << '\n';
}

void run(const penta::runtime::ExecutionOptions& options,const std::string& source) {
    const auto result=penta::runtime::execute(source,{},options);
    if(!result.ok()){
        report(result);
        throw std::runtime_error("Studio tree script failed");
    }
}

double compose(double left,double right) {return std::tanh(.9*left-.4*right+.15);}

std::string weights(std::string_view dtype) {
    return "mltensor embedding="+mlImport("[.2;-.7;1.1]",dtype)+";\n"+
        "mltensor w_left="+mlImport("[.9]",dtype)+";\n"+
        "mltensor w_right="+mlImport("[-.4]",dtype)+";\n"+
        "mltensor node_b="+mlImport("[.15]",dtype)+";\n"+
        "mltensor scorer="+mlImport("[.8]",dtype)+";\n";
}

void scores(const penta::runtime::ExecutionOptions& options,std::span<const Sample> samples,
        std::span<const double> expected,std::string_view device,std::string_view dtype,double tolerance) {
    std::string source=std::string(encoder)+"string study_device=\""+std::string(device)+"\";\n"+
        forest(makePlan(samples),dtype)+weights(dtype)+R"P(
mlmodel fitted=mlbuild(@tree_score,options(tokens=mlinput_like(lookups),
    lhs=mlinput_like(left_maps),rhs=mlinput_like(right_maps),branch_mask=mlinput_like(branch_rows),
    selector=mlinput_like(selectors),embedding=mlparameter(embedding),
    weight_l=mlconstant(w_left),weight_r=mlconstant(w_right),
    node_bias=mlconstant(node_b),readout=mlconstant(scorer)));
mltensor predictions=mlpredict(fitted,options(tokens=lookups,lhs=left_maps,
    rhs=right_maps,branch_mask=branch_rows,selector=selectors));
assert(mlinfo(predictions).device==study_device);
tensor seen=mlhost(predictions,"tensor");
)P";
    for(std::size_t i=0;i<samples.size();++i)
        source += "assert(abs(seen("+std::to_string(i+1)+",1,1)-("+value(expected[i])+
            "))<"+value(tolerance)+");\n";
    run(options,source);
}

void reverse(const penta::runtime::ExecutionOptions& options,std::span<const Sample> samples,
        std::string_view device,std::string_view dtype,double tolerance) {
    std::string source=std::string(encoder)+"string study_device=\""+std::string(device)+"\";\n"+
        forest(makePlan(samples),dtype)+weights(dtype)+R"P(
record outcome=mlvaluegrad(@tree_loss,options(embedding=embedding),options(tokens=lookups,
    lhs=left_maps,rhs=right_maps,branch_mask=branch_rows,selector=selectors,
    weight_l=w_left,weight_r=w_right,node_bias=node_b,readout=scorer));
assert(outcome.used.embedding==1);
matrix observed=mlhost(outcome.gradients.embedding,"matrix");
)P";
    // Repeated leaf occurrences and an intentionally shared node use the same
    // embedding row. Different graph paths must all contribute.
    const double f=compose(.2,.2);
    const double expected=.8*(1-f*f)*(.9-.4)*samples.size();
    source += "assert(abs(observed(1,1)-"+value(expected)+")<"+value(tolerance)+
        " && abs(observed(2,1))+abs(observed(3,1))<"+value(tolerance)+");\n";
    run(options,source);
}

void negativePlans(const penta::runtime::ExecutionOptions& options) {
    constexpr std::array malformed{
        "mltreeplan([3],[0],[0],[1],[1,2],[1],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1],[1],[0],[1],[1,2],[1],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1],[0],[0],[2],[1,2],[1],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1],[0],[0],[1],[0,2],[1],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1,2],[0,1],[0,1],[1,0],[1,2,3],[1,2],[1,1],[1,2,3],options(vocabulary=1));",
        "mltreeplan([1,2],[0,2],[0,1],[1,0],[1,3],[2],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1,1],[0,0],[0,0],[1,1],[1,2,3],[1,1],[1,1],[1,2,3],options(vocabulary=1));",
        "mltreeplan([1,1],[0,0],[0,0],[1,1],[1,3],[1],[1],[1,2],options(vocabulary=1));",
        "mltreeplan([1,2],[0,1],[0,1],[1,0],[1,3],[2],[1],[1,2],options(vocabulary=1,depth=0));",
        "mltreeplan([1],[0],[0],[1],[1,2],[1],[0],[1,2],options(vocabulary=1));",
        "mltreeplan([1,2],[0,1.5],[0,1],[1,0],[1,3],[2],[1],[1,2],options(vocabulary=1));"
    };
    for(const auto* expression:malformed){
        const auto result=penta::runtime::execute(expression,{},options);
        const auto recognized=std::any_of(result.runtimeDiagnostics.begin(),result.runtimeDiagnostics.end(),
            [](const auto& item){return item.code=="R2784";});
        if(result.ok()||!recognized){
            report(result);
            throw std::runtime_error("Malformed packed tree was not rejected with R2784");
        }
    }
    run(options,R"P(
record signed_plan=mltreeplan([1,2],[0,1],[0,1],[1,0],[1,3],[2,1,2],[-2,1,3],[1,4],
    options(vocabulary=1,width=3,terms=4));
tensor signs=signed_plan.term_weights;
tensor selector_map=signed_plan.term_roots;
tensor merged=signed_plan.roots;
assert(signs(1,1,1)==-2 && signs(1,1,2)==1 && signs(1,1,3)==3 && signs(1,1,4)==0);
assert(selector_map(1,1,2)==1 && selector_map(1,2,1)==1 && selector_map(1,3,2)==1);
assert(merged(1,1,1)==1 && merged(1,1,2)==1 && merged(1,1,3)==0);
)P");
}
}

int main(int argc,char** argv) {
    if(argc!=3){
        std::cerr << "Usage: penta_ml_tree_language_tests cpu|cuda|cuda-optional|core <modules>\n";
        return 2;
    }
    const std::string_view mode=argv[1];
    if(mode!="cpu"&&mode!="cuda"&&mode!="cuda-optional"&&mode!="core")return 2;
    penta::runtime::ExecutionOptions options;
    options.numericModuleDirectory=std::filesystem::absolute(argv[2]);
    options.allowFigures=false;
    try{
        negativePlans(options);
        if(mode=="core"){
            const auto missing=penta::runtime::execute("mltensor(1.0);",{},options);
            if(missing.ok())throw std::runtime_error("Core profile unexpectedly activated an ML provider");
            return 0;
        }
        const auto device=mode=="cpu"?"cpu":"cuda:0";
        if(mode=="cuda-optional"){
            const auto available=penta::runtime::execute("assert(mldevices().cuda_count>0);",{},options);
            if(!available.ok())return 77;
        }
        const std::array<Sample,5> samples{{
            {{1},{2},{0,1,2}},{{2},{1},{0,1,2}},{{1},{2},{0,1,2},{3},{0,3,4}},
            {{1},{2},{3},{0,2,3},{0,1,4}},{{1}}
        }};
        const std::array<double,5> expected{.8*compose(.2,-.7),.8*compose(-.7,.2),
            .8*compose(compose(.2,-.7),1.1),.8*compose(.2,compose(-.7,1.1)),.8*.2};
        const std::array<Sample,5> reordered{samples[3],samples[4],samples[1],samples[0],samples[2]};
        const std::array<double,5> permuted{expected[3],expected[4],expected[1],expected[0],expected[2]};
        const std::array<Sample,2> repeated{{{{1},{1},{0,1,2}},{{1},{0,1,1}}}};
        for(const auto* dtype:{"float64","float32"}){
            const double tolerance=std::string_view(dtype)=="float64"?2e-12:3e-6;
            scores(options,samples,expected,device,dtype,tolerance);
            scores(options,reordered,permuted,device,dtype,tolerance);
            for(std::size_t i=0;i<samples.size();++i)
                scores(options,std::span(samples).subspan(i,1),std::span(expected).subspan(i,1),device,dtype,tolerance);
            reverse(options,repeated,device,dtype,tolerance);
            reverse(options,std::span(repeated).first(1),device,dtype,tolerance);
            reverse(options,std::span(repeated).last(1),device,dtype,tolerance);
        }
        std::cout << "Ordered tree scores and repeated-token gradients passed on " << device << " in float64 and float32.\n";
    }catch(const std::exception& error){
        std::cerr << error.what() << '\n';
        return 1;
    }
}

