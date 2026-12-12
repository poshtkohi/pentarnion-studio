#include "ordered_identity.hpp"

#include <boost/multiprecision/cpp_int.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>

namespace penta::ordered {
namespace {
using Terms = std::vector<std::pair<std::string,std::string>>;
using Rational = boost::multiprecision::cpp_rational;

std::array<std::string,2> bracket(std::string_view p) {
    const std::string a(1,p[0]), b(1,p[1]), c(1,p[2]);
    return {"(("+a+"*"+b+")*"+c+")","("+a+"*("+b+"*"+c+"))"};
}

Terms associators(std::initializer_list<std::pair<std::string_view,int>> group) {
    Terms result;
    for (const auto& [p,weight] : group) {
        const auto words=bracket(p);
        result.emplace_back(std::to_string(weight),words[0]);
        result.emplace_back(std::to_string(-weight),words[1]);
    }
    return result;
}

Claim power(std::string_view algebra, bool fifth) {
    if(fifth) return fromWords(algebra,1,{{"1","(((x*x)*(x*x))*x)"},{"-1","(x*((x*x)*(x*x)))"}});
    return fromWords(algebra,1,{{"1","(((x*x)*x)*x)"},{"-1","((x*x)*(x*x))"}});
}

std::vector<std::string> orderedWords(const Claim& claim,const std::vector<unsigned>& permutation) {
    std::vector<std::string> output;
    for(const auto& node : claim.nodes) {
        if(node.variable) output.emplace_back(1,static_cast<char>('a'+permutation[node.variable-1]));
        else output.push_back("("+output[node.left-1]+"*"+output[node.right-1]+")");
    }
    return output;
}

std::string coefficientText(const Rational& r) {
    std::ostringstream s;
    s<<r;
    return s.str();
}
}

std::string normalizedGroup(const Claim& claim) {
    // Canonicalize the polynomial independently of term order, variable aliases
    // and a common nonzero rational factor. Never reorder a word's children.
    std::vector<unsigned> permutation(claim.variables.size());
    std::iota(permutation.begin(),permutation.end(),0);
    std::string best;
    do {
        const auto words=orderedWords(claim,permutation);
        std::map<std::string,Rational> collected;
        for(const auto& t : claim.terms) collected[words[t.root-1]]+=Rational(t.coefficient);
        for(auto it=collected.begin();it!=collected.end();) {
            if(it->second==0) it=collected.erase(it); else ++it;
        }
        const Rational divisor=collected.empty()?Rational(1):collected.begin()->second;
        std::string key=std::to_string(claim.degree)+":";
        for(const auto& [word,coefficient] : collected)
            key+=coefficientText(coefficient/divisor)+"*"+word+";";
        if(best.empty()||key<best) best=std::move(key);
    } while(std::next_permutation(permutation.begin(),permutation.end()));
    return best;
}

Claim fixture(std::string_view algebra,std::string_view name) {
    if(name=="associator") return fromWords(algebra,3,associators({{"xyz",1}}));
    if(name=="commutator") return fromWords(algebra,3,{
        {"1",bracket("xyz")[0]},{"-1",bracket("yxz")[0]}});
    if(name=="polarization") return fromWords(algebra,3,associators(
        {{"xyz",1},{"xzy",1},{"yxz",1},{"yzx",1},{"zxy",1},{"zyx",1}}));
    if(name=="repeated") return fromWords(algebra,3,{
        {"1","((x*x)*z)"},{"-1","(x*(x*z))"}});
    if(name=="power4") return power(algebra,false);
    if(name=="power5") return power(algebra,true);
    throw std::invalid_argument("Unknown ordered fixture. Use associator, commutator, polarization, repeated, power4 or power5.");
}

std::vector<Sample> corpus(std::string_view algebra,bool heldOut) {
    std::vector<Sample> result;
    const auto append=[&](std::string group,Terms terms){
        result.push_back({std::move(group),fromWords(algebra,3,terms)});
    };
    if(heldOut) {
        for(const auto name:{"associator","commutator","polarization","repeated"})
            result.push_back({name,fixture(algebra,name)});
        append("three-unequal-terms",{{"2",bracket("xyz")[0]},
            {"-1",bracket("xyz")[1]},{"-1",bracket("zyx")[1]}});
        append("mixed-bracket-order",{{"1",bracket("xyz")[0]},{"-1",bracket("zxy")[1]}});
        return result;
    }
    if(algebra=="A_gamma_v1") {
        // The degree-three multilinear positive is reserved for the hold-out
        // set. Distinct, bounded power expressions supply training positives.
        result.push_back({"fourth-power",power(algebra,false)});
        result.push_back({"fifth-power",power(algebra,true)});
        result.push_back({"fourth-power",fromWords(algebra,1,{{"2","(((x*x)*x)*x)"},{"-1","((x*x)*(x*x))"}})});
        result.push_back({"fifth-power",fromWords(algebra,1,{{"2","(((x*x)*(x*x))*x)"},{"-1","(x*((x*x)*(x*x)))"}})});
    }
    append("two-associators",associators({{"xyz",1},{"yxz",-1}}));
    append("weighted-associators",associators({{"xyz",2},{"yzx",1},{"zxy",-1}}));
    append("permutation-within-left-three",{{"1",bracket("xyz")[0]},
        {"2",bracket("xzy")[0]},{"-3",bracket("zxy")[0]}});
    append("weighted-alternating-brackets",{{"1",bracket("xyz")[0]},
        {"-2",bracket("yzx")[1]},{"1",bracket("zyx")[0]}});
    append("weighted-pair-right",{{"2",bracket("xyz")[1]},{"-1",bracket("yzx")[1]}});
    append("four-varied-words",{{"2",bracket("xyz")[0]},{"-2",bracket("yzx")[0]},
        {"-1",bracket("xzy")[1]},{"1",bracket("zyx")[1]}});
    return result;
}

Packed pack(const std::vector<Sample>& samples,const VerifyOptions& options,bool labels) {
    Packed result;
    result.offsets.push_back(1);
    result.termOffsets.push_back(1);
    for(const auto& sample:samples) {
        const auto& claim=sample.claim;
        const auto offset=result.kind.size();
        for(const auto& node:claim.nodes) {
            result.kind.push_back(node.variable?1:2);
            result.left.push_back(node.left?static_cast<double>(offset+node.left):0);
            result.right.push_back(node.right?static_cast<double>(offset+node.right):0);
            result.token.push_back(node.variable);
        }
        for(const auto& term:claim.terms) {
            result.roots.push_back(static_cast<double>(offset+term.root));
            result.coefficients.push_back(Rational(term.coefficient).convert_to<double>());
        }
        result.offsets.push_back(static_cast<double>(result.kind.size()+1));
        result.termOffsets.push_back(static_cast<double>(result.roots.size()+1));
        if(labels) {
            const auto outcome=verify(claim,options).at("exact").at("status").get<std::string>();
            if(outcome=="unresolved") throw std::runtime_error("A training candidate lacks a verified label: "+sample.group);
            result.labels.push_back(outcome=="proven"?1:0);
        }
    }
    return result;
}

Json compare(std::string_view algebra,const std::vector<double>& scores,std::size_t budget,const VerifyOptions& options) {
    const auto train=corpus(algebra,false), held=corpus(algebra,true);
    if(scores.size()!=held.size()||!budget||budget>held.size() ||
       !std::all_of(scores.begin(),scores.end(),[](double x){return std::isfinite(x);}))
        throw std::invalid_argument("Supply one finite score per held-out candidate and a valid exact-check budget.");
    std::set<std::string> trainGroups,trainForms;
    for(const auto& sample:train) {
        trainGroups.insert(sample.group);
        trainForms.insert(normalizedGroup(sample.claim));
    }
    for(const auto& sample:held)
        if(trainGroups.contains(sample.group)||trainForms.contains(normalizedGroup(sample.claim)))
            throw std::logic_error("Training and held-out splits overlap by source group or exact normalized polynomial.");
    std::vector<std::size_t> model(held.size()), baseline;
    std::iota(model.begin(),model.end(),0);
    baseline=model;
    std::vector<std::string> ids;
    for(const auto& sample:held) ids.push_back(envelope(sample.claim).at("claim_id").get<std::string>());
    std::sort(model.begin(),model.end(),[&](auto a,auto b){
        return scores[a]==scores[b]?ids[a]<ids[b]:scores[a]>scores[b];
    });
    std::sort(baseline.begin(),baseline.end(),[&](auto a,auto b){
        const auto x=held[a].claim.nodes.size(),y=held[b].claim.nodes.size();
        return x==y?ids[a]<ids[b]:x<y;
    });
    const auto run=[&](const auto& order) {
        Json checked=Json::array();
        std::map<std::string,std::size_t> counts{{"proven",0},{"disproved",0},{"unresolved",0}};
        std::size_t work=0,tuples=0;
        const auto started=std::chrono::steady_clock::now();
        for(std::size_t i=0;i<budget;++i) {
            auto result=verify(held[order[i]].claim,options);
            const auto& exact=result.at("exact");
            ++counts[exact.at("status").template get<std::string>()];
            work+=exact.at("work").template get<std::size_t>();
            tuples+=exact.at("basis_tuples").template get<std::size_t>();
            checked.push_back(std::move(result));
        }
        const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
        Json sequence=Json::array();
        for(const auto index:order)sequence.push_back({{"claim_id",ids[index]},{"source_group",held[index].group},
            {"nodes",held[index].claim.nodes.size()},{"score",scores[index]}});
        return Json{{"counts",counts},{"basis_tuples",tuples},{"verifier_work",work},{"ranking",std::move(sequence)},
                    {"seconds",elapsed},{"checked",std::move(checked)}};
    };
    auto baselineRun=run(baseline),modelRun=run(model);
    const auto classCounts=[&](const std::vector<Sample>& samples,bool training) {
        std::map<std::string,std::size_t> counts{{"proven",0},{"disproved",0},{"unresolved",0}};
        auto limits=options; limits.expandRepeated=training;
        for(const auto& sample:samples) ++counts[verify(sample.claim,limits).at("exact").at("status").get<std::string>()];
        return counts;
    };
    return {{"format","StudioIdentityRanking-v1"},{"algebra",algebra},{"budget",budget},
        {"tuple_limit",options.tupleLimit},{"tie_rule","ascending stable claim SHA-256"},
        {"baseline_rule","fewest ordered nodes"},{"learning_rule","descending resident model score"},
        {"split_rule","source-template groups and normalized signed polynomials disjoint"},
        {"balance_audit","separate full-corpus audit after both runs, excluded from each budget and timing"},
        {"train_balance",classCounts(train,true)},{"heldout_balance",classCounts(held,false)},
        {"fixed_vocabulary",{"x","y","z"}},{"features",{"kind","left","right","variable","term_root","rational_weight"}},
        {"baseline",std::move(baselineRun)},{"model",std::move(modelRun)}};
}
}

