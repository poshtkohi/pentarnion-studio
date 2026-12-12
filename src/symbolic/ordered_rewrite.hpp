#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace penta::symbolic::rewrite {
using Json=nlohmann::json;
inline constexpr char ruleFormat[]="PentarnionOrderedRewrite-v1";
inline constexpr std::size_t maximumRules=16, maximumSteps=128, maximumDepth=32;
inline constexpr std::size_t maximumTreeNodes=512, maximumTreeBytes=100000;
inline constexpr std::size_t maximumRuleBytes=4096, maximumHistoryBytes=256*1024;

enum class Guard { allowed, excluded, unknown };

class Error final : public std::runtime_error {
public:
    Error(const char* message,bool limited=false) : std::runtime_error(message), resourceLimit(limited) {}
    const bool resourceLimit;
};

class Budget {
public:
    explicit Budget(std::function<void()> tick) : tick_(std::move(tick)) {}
    void charge() {
        if(++used_>200000)throw Error("Ordered rewrite exceeded its 200000-visit work allowance.",true);
        if(tick_)tick_();
    }
private:
    std::function<void()> tick_;
    std::size_t used_=0;
};

inline int precedence(char token) {
    switch(token) {
    case '+':case '-':return 1;
    case '*':case '/':return 2;
    case '^':return 3;
    default:return 0;
    }
}

class PatternParser {
public:
    explicit PatternParser(std::string_view input) : input_(input) {
        if(input_.size()>maximumRuleBytes)
            throw Error("An ordered rewrite pattern is limited to 4096 bytes.",true);
    }
    Json parse() {
        auto result=expression(1,1);
        spaces();
        if(index_!=input_.size())throw Error("Invalid syntax in ordered rewrite pattern.");
        return result;
    }
private:
    std::string_view input_;
    std::size_t index_=0,nodes_=0;
    static bool letters(char c) { return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'; }
    static bool digits(char c) { return c>='0'&&c<='9'; }
    void spaces() {
        while(index_<input_.size()&&(input_[index_]==' '||input_[index_]=='\t'||
              input_[index_]=='\r'||input_[index_]=='\n'))++index_;
    }
    void addNode(std::size_t depth) {
        if(++nodes_>128||depth>maximumDepth)
            throw Error("An ordered rewrite pattern is limited to depth 32 and 128 nodes.",true);
    }
    Json atom(std::size_t depth) {
        spaces();
        if(index_==input_.size())throw Error("Expected an operand in ordered rewrite pattern.");
        if(depth>maximumDepth)
            throw Error("An ordered rewrite pattern is limited to depth 32 and 128 nodes.",true);
        if(input_[index_]=='(') {
            ++index_;
            auto result=expression(1,depth+1);
            spaces();
            if(index_==input_.size()||input_[index_++]!=')')
                throw Error("A parenthesis in the ordered rewrite pattern is unmatched.");
            return result;
        }
        const auto start=index_;
        const bool wildcard=input_[index_]=='$';
        if(wildcard)++index_;
        if(index_==input_.size()||!letters(input_[index_]))
            throw Error("Use a leaf name or a $wildcard in an ordered rewrite pattern.");
        while(index_<input_.size()&&(letters(input_[index_])||digits(input_[index_])))++index_;
        if(index_-start>(wildcard?65u:64u))throw Error("An ordered rewrite leaf name exceeds 64 characters.",true);
        addNode(depth);
        return {{"kind",wildcard?"wildcard":"label"},{"label",input_.substr(start,index_-start)}};
    }
    Json expression(int minimum,std::size_t depth) {
        auto left=atom(depth);
        while(true) {
            spaces();
            if(index_==input_.size())return left;
            const char op=input_[index_];
            const int order=precedence(op);
            if(order<minimum)return left;
            ++index_;
            auto right=expression(order+(op!='^'),depth+1);
            addNode(depth);
            left={{"kind","binary"},{"operation",std::string(1,op)},{"left",std::move(left)},{"right",std::move(right)}};
        }
    }
};

inline void patternLeaves(const Json& node,std::set<std::string>& result,std::size_t depth=1) {
    if(depth>maximumDepth)throw Error("An ordered rewrite pattern is limited to depth 32.",true);
    if(node.at("kind")=="binary") {
        patternLeaves(node.at("left"),result,depth+1);
        patternLeaves(node.at("right"),result,depth+1);
    } else result.insert(node.at("label").get<std::string>());
}

struct Rule {
    Json pattern;
    Json replacement;
    Guard guard=Guard::allowed;
};

inline Rule compile(std::string_view pattern,std::string_view replacement) {
    Rule rule{PatternParser(pattern).parse(),PatternParser(replacement).parse()};
    std::set<std::string> bound,used;
    patternLeaves(rule.pattern,bound);
    patternLeaves(rule.replacement,used);
    if(!std::includes(bound.begin(),bound.end(),used.begin(),used.end()))
        throw Error("Every replacement leaf must already occur in its rewrite pattern.");
    return rule;
}

inline std::size_t inspect(const Json& node,Budget& budget,std::size_t& count,std::size_t depth=1) {
    budget.charge();
    if(++count>maximumTreeNodes||depth>maximumDepth)
        throw Error("Ordered algebra rewrite trees are limited to depth 32 and 512 nodes.",true);
    const auto kind=node.value("kind",std::string{});
    if(kind=="binary") {
        const auto op=node.value("operation",std::string{});
        if(op.size()!=1||!precedence(op.front())||!node.contains("left")||!node.contains("right"))
            throw Error("The retained algebra tree has an unsupported binary operator.");
        const auto left=inspect(node.at("left"),budget,count,depth+1);
        const auto right=inspect(node.at("right"),budget,count,depth+1);
        return 1+std::max(left,right);
    }
    if(kind!="coefficients"&&kind!="scalar")
        throw Error("The retained algebra tree has an unsupported leaf.");
    const auto& entries=node.at("entries");
    if(!entries.is_array()||entries.empty()||entries.size()>64||(kind=="scalar"&&entries.size()!=1))
        throw Error("The retained algebra tree has an invalid coefficient list.");
    for(const auto& entry:entries)
        if(!entry.is_string()||entry.get_ref<const std::string&>().empty())
            throw Error("The retained algebra tree has an invalid coefficient source.");
    if(node.contains("label")&&!node.at("label").is_string())
        throw Error("The retained algebra tree has an invalid leaf label.");
    return 0;
}

inline std::size_t annotateDepth(Json& node) {
    if(node.at("kind")!="binary")return 0;
    const auto left=annotateDepth(node.at("left"));
    const auto right=annotateDepth(node.at("right"));
    const auto depth=1+std::max(left,right);
    node["depth"]=depth;
    return depth;
}

inline bool same(const Json& a,const Json& b,Budget& budget) {
    budget.charge();
    if(a.at("kind")!=b.at("kind"))return false;
    if(a.at("kind")=="binary")
        return a.at("operation")==b.at("operation")&&
               same(a.at("left"),b.at("left"),budget)&&same(a.at("right"),b.at("right"),budget);
    return a.at("entries")==b.at("entries");
}

using Captures=std::map<std::string,const Json*>;
inline bool match(const Json& pattern,const Json& tree,Captures& captures,Budget& budget) {
    budget.charge();
    const auto& kind=pattern.at("kind");
    if(kind=="binary")
        return tree.at("kind")=="binary"&&tree.at("operation")==pattern.at("operation")&&
            match(pattern.at("left"),tree.at("left"),captures,budget)&&
            match(pattern.at("right"),tree.at("right"),captures,budget);
    const auto& name=pattern.at("label").get_ref<const std::string&>();
    if(kind=="label"&&(tree.at("kind")=="binary"||tree.value("label",std::string{})!=name))return false;
    const auto [where,created]=captures.emplace(name,&tree);
    return created||same(*where->second,tree,budget);
}

inline Json instantiate(const Json& pattern,const Captures& captures,Budget& budget,std::size_t& measure) {
    budget.charge();
    if(pattern.at("kind")=="binary") {
        measure+=80;
        auto left=instantiate(pattern.at("left"),captures,budget,measure);
        auto right=instantiate(pattern.at("right"),captures,budget,measure);
        return {{"kind","binary"},{"operation",pattern.at("operation")},{"left",std::move(left)},{"right",std::move(right)}};
    }
    const auto& leaf=*captures.at(pattern.at("label").get<std::string>());
    measure+=leaf.dump().size();
    if(measure>maximumTreeBytes)throw Error("An ordered rewrite expanded the algebra tree beyond 100000 bytes.",true);
    return leaf;
}

struct Candidate {
    Json* node=nullptr;
    Json replacement;
    std::size_t rule=0;
    std::string path;
    bool blocked=false;
};

inline std::optional<Candidate> next(Json& tree,const std::vector<Rule>& rules,Budget& budget,const std::string& path) {
    budget.charge();
    for(std::size_t index=0;index<rules.size();++index) {
        const auto& rule=rules[index];
        if(rule.guard==Guard::excluded)continue;
        Captures captures;
        if(!match(rule.pattern,tree,captures,budget))continue;
        std::size_t measure=0;
        auto replacement=instantiate(rule.replacement,captures,budget,measure);
        if(same(tree,replacement,budget))continue;
        return Candidate{&tree,std::move(replacement),index+1,path,rule.guard==Guard::unknown};
    }
    if(tree.at("kind")=="binary") {
        if(auto left=next(tree.at("left"),rules,budget,path+".L"))return left;
        return next(tree.at("right"),rules,budget,path+".R");
    }
    return {};
}

struct Result {
    Json tree;
    Json history=Json::array();
    std::string status="unchanged";
    std::size_t blockedRule=0;
    std::string blockedPath;
};

inline Result apply(Json tree,const std::vector<Rule>& rules,std::size_t steps,std::function<void()> tick={}) {
    if(rules.empty()||rules.size()>maximumRules||steps==0||steps>maximumSteps)
        throw Error("Supply 1 to 16 rewrite rules and a step budget from 1 to 128.");
    Budget budget(std::move(tick));
    std::size_t count=0;
    inspect(tree,budget,count);
    if(tree.dump().size()>maximumTreeBytes)
        throw Error("The retained algebra tree exceeds 100000 bytes.",true);
    Result result{std::move(tree),Json::array(),"unchanged",0,{}};
    std::size_t historyBytes=0;
    while(true) {
        try {
            auto candidate=next(result.tree,rules,budget,"root");
            if(!candidate)return result;
            if(candidate->blocked) {
                result.status="guard_unresolved";
                result.blockedRule=candidate->rule;
                result.blockedPath=std::move(candidate->path);
                return result;
            }
            if(result.history.size()>=steps) {
                result.status="step_limit";
                return result;
            }
            auto event=Json{{"rule",candidate->rule},{"path",candidate->path},
                            {"before",*candidate->node},{"after",candidate->replacement}};
            const auto eventBytes=event.dump().size()+1;
            if(eventBytes>maximumHistoryBytes-historyBytes) {
                result.status="history_limit";
                return result;
            }
            auto previous=std::move(*candidate->node);
            *candidate->node=std::move(candidate->replacement);
            try {
                count=0;
                inspect(result.tree,budget,count);
                if(result.tree.dump().size()>maximumTreeBytes)
                    throw Error("An ordered rewrite expanded the algebra tree beyond 100000 bytes.",true);
            } catch(...) {
                *candidate->node=std::move(previous);
                throw;
            }
            historyBytes+=eventBytes;
            result.history.push_back(std::move(event));
            result.status="rewritten";
        } catch(const Error& error) {
            if(!error.resourceLimit)throw;
            result.status="resource_limit";
            return result;
        }
    }
}
}
