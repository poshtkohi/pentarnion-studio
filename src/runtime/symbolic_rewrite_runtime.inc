    struct OrderedRuleData {
        std::string name, pattern, replacement, required;
        std::optional<ConditionalRecord> when;
    };

    static bool rewriteProperty(std::string_view name) {
        return name=="associative"||name=="commutative"||name=="alternative"||
               name=="power_associative"||name=="unital";
    }

    static symbolic::rewrite::Guard algebraRewriteGuard(const SymbolicData& data,std::string_view property) {
        using G=symbolic::rewrite::Guard;
        if(property.empty())return G::allowed;
        if(!data.algebra)return G::unknown;
        const auto value=exactConditionalProperty(*data.algebra,conditionalAlgebraProperty(*data.algebra,property));
        return value?(*value?G::allowed:G::excluded):G::unknown;
    }

    static std::string rewriteGuardText(symbolic::rewrite::Guard guard) {
        using G=symbolic::rewrite::Guard;
        return guard==G::allowed?"true":guard==G::excluded?"false":"unknown";
    }

    bool isOrderedRule(const Value& value) const {
        const auto* fields=recordFields(value);
        if(!fields)return false;
        const auto marker=fields->find("format");
        if(marker==fields->end())return false;
        const auto* text=std::get_if<std::string>(&marker->second);
        return text&&*text==symbolic::rewrite::ruleFormat;
    }

    const std::string& rewriteOptionText(const Value& value,SourceSpan span) {
        const auto* text=std::get_if<std::string>(&value);
        if(!text)fail("R2560","The ordered rewrite option requires text.",span);
        return *text;
    }

    OrderedRuleData readOrderedRule(const Value& value,SourceSpan span) {
        const auto* fields=recordFields(value);
        if(!fields||!isOrderedRule(value)||!fields->contains("name")||!fields->contains("pattern")||
           !fields->contains("replacement")||!fields->contains("requires")||!fields->contains("when"))
            fail("R2560","Supply a record created with symrule.",span);
        OrderedRuleData rule{
            rewriteOptionText(fields->at("name"),span),rewriteOptionText(fields->at("pattern"),span),
            rewriteOptionText(fields->at("replacement"),span),rewriteOptionText(fields->at("requires"),span),{}};
        if(rule.name.size()>128||(!rule.required.empty()&&!rewriteProperty(rule.required)))
            fail("R2560","Invalid name or exact algebra property in the ordered rewrite rule.",span);
        const auto& condition=fields->at("when");
        if(const auto* empty=std::get_if<std::string>(&condition);empty&&empty->empty())return rule;
        rule.when=readConditionalRecord(condition,symbolic::predicate::conditionFormat,span);
        return rule;
    }

    SymbolicData reconstructRewrittenAlgebra(const SymbolicJson& node,const SymbolicData& original,SourceSpan span) {
        tick(span);
        const auto& kind=node.at("kind");
        if(kind=="binary") {
            auto left=reconstructRewrittenAlgebra(node.at("left"),original,span);
            auto right=reconstructRewrittenAlgebra(node.at("right"),original,span);
            const auto& op=node.at("operation").get_ref<const std::string&>();
            const bool a=left.type==Type::SymbolicElement,b=right.type==Type::SymbolicElement;
            if((op=="/"&&b)||(op=="^"&&b))
                fail("R2560","The rewritten tree needs a central scalar divisor or exponent.",span);
            auto result=workflowBinary(std::move(left),std::move(right),op,span);
            if(a||b) {
                if(!result.metadata.contains("ordered"))
                    fail("R1005","The rewritten algebra operation exceeds its ordered provenance allowance.",span);
            }
            return result;
        }
        SymbolicData result;
        result.entries=node.at("entries").get<std::vector<std::string>>();
        if(kind=="coefficients") {
            if(result.entries.size()!=original.rows)
                fail("R2560","A retained rewrite leaf has an incompatible algebra dimension.",span);
            result.type=Type::SymbolicElement;
            result.algebra=original.algebra;
            result.gamma=original.gamma;
            result.rows=original.rows;
        }
        if(node.contains("label"))result.metadata["operand_name"]=node.at("label");
        return result;
    }

    std::optional<Value> orderedRewriteWorkflow(const Expr& expression,std::size_t depth) {
        const auto& name=expression.text;
        if(name!="symrule"&&name!="symrewrite")return {};
        const auto span=expression.span;
        const auto& args=expression.children;
        const auto evaluated=[&](std::size_t i){return evaluate(*args.at(i),depth+1);};
        namespace rewrite=symbolic::rewrite;
        try {
            if(name=="symrule") {
                const auto pattern=std::get<std::string>(evaluated(0));
                const auto replacement=std::get<std::string>(evaluated(1));
                std::string label,required;
                Value when{std::string{}};
                if(args.size()==3) {
                    const auto options=evaluated(2);
                    const auto* fields=recordFields(options);
                    if(!fields)fail("R2560","Ordered rewrite options must be a record.",span);
                    for(const auto& [key,entry]:*fields) {
                        if(key=="name")label=rewriteOptionText(entry,span);
                        else if(key=="requires")required=rewriteOptionText(entry,span);
                        else if(key=="when") {
                            (void)readConditionalRecord(entry,symbolic::predicate::conditionFormat,span);
                            when=entry;
                        } else fail("R2560","Unknown ordered rewrite rule option: "+key+'.',span);
                    }
                }
                if(label.size()>128||(!required.empty()&&!rewriteProperty(required)))
                    fail("R2560","Use a short rule name and an available exact algebra property.",span);
                (void)rewrite::compile(pattern,replacement);
                return makeRecord({{"format",std::string(rewrite::ruleFormat)},{"name",std::move(label)},
                    {"pattern",pattern},{"replacement",replacement},{"requires",std::move(required)},{"when",std::move(when)}},span);
            }

            auto target=workflowLift(*args.at(0),depth+1);
            if(target.type!=Type::SymbolicElement||target.complex||target.approximate||!target.metadata.contains("ordered"))
                fail("R2560","Ordered rewrites require a real exact symbolic algebra expression with a retained bracketed tree.",span);
            workflowApply(target,workflowInvoke(workflowRequest(target,"simplify"),span));
            if(target.approximate)fail("R2560","Approximate algebra data cannot enter an exact ordered rewrite.",span);

            std::vector<OrderedRuleData> supplied;
            Value bindingOptions=makeRecord({},span);
            std::size_t stepLimit=32;
            for(std::size_t i=1;i<args.size();++i) {
                const auto argument=evaluated(i);
                if(isOrderedRule(argument)) {
                    supplied.push_back(readOrderedRule(argument,span));
                    continue;
                }
                const auto* options=recordFields(argument);
                if(!options||i!=args.size()-1||options->contains("format"))
                    fail("R2560","Supply ordered rewrite rules, followed by optional settings.",span);
                for(const auto& [key,entry]:*options) {
                    if(key=="max_steps") {
                        const auto limit=integer(entry,span);
                        if(limit<1||limit>static_cast<I>(rewrite::maximumSteps))
                            fail("R2560","The ordered rewrite step budget must lie between 1 and 128.",span);
                        stepLimit=static_cast<std::size_t>(limit);
                    } else if(key=="bindings") {
                        if(!recordFields(entry))fail("R2560","Exact rewrite bindings require options(name=value).",span);
                        bindingOptions=entry;
                    } else fail("R2560","Unknown ordered rewrite option: "+key+'.',span);
                }
            }
            if(supplied.empty()||supplied.size()>rewrite::maximumRules)
                fail("R2560","An ordered rewrite needs 1 to 16 rules.",span);

            std::vector<rewrite::Rule> rules;
            auto guards=SymbolicJson::array();
            std::set<std::string> matchedBindings;
            for(std::size_t i=0;i<supplied.size();++i) {
                const auto& spec=supplied[i];
                auto rule=rewrite::compile(spec.pattern,spec.replacement);
                const auto algebraGuard=algebraRewriteGuard(target,spec.required);
                auto predicateGuard=rewrite::Guard::allowed;
                auto proof=SymbolicJson{{"rule",i+1},{"name",spec.name},{"pattern",spec.pattern},
                    {"replacement",spec.replacement},{"requires",spec.required},{"algebra",rewriteGuardText(algebraGuard)}};
                if(spec.when) {
                    std::map<std::string,Value> relevant;
                    const auto* fields=recordFields(bindingOptions);
                    if(!fields)fail("R2560","Rewrite bindings require an options record.",span);
                    for(const auto& [label,value]:*fields) {
                        if(std::none_of(spec.when->names.begin(),spec.when->names.end(),
                            [&](const auto& symbol){return symbol.second==label;}))continue;
                        relevant.emplace(label,value);
                        matchedBindings.insert(label);
                    }
                    const auto bindings=conditionalBindings(spec.when->names,makeRecord(std::move(relevant),span),span);
                    const auto response=workflowInvoke({{"action","symbolic_condition_truth"},
                        {"condition",spec.when->tree},{"bindings",bindings}},span);
                    const auto truth=response.at("truth");
                    predicateGuard=truth=="true"?rewrite::Guard::allowed:
                        truth=="false"?rewrite::Guard::excluded:rewrite::Guard::unknown;
                    proof["when"]=spec.when->text;
                    proof["bindings"]=bindings;
                }
                rule.guard=algebraGuard==rewrite::Guard::excluded||predicateGuard==rewrite::Guard::excluded?
                    rewrite::Guard::excluded:algebraGuard==rewrite::Guard::unknown||predicateGuard==rewrite::Guard::unknown?
                    rewrite::Guard::unknown:rewrite::Guard::allowed;
                proof["predicate"]=rewriteGuardText(predicateGuard);
                proof["condition"]=rewriteGuardText(rule.guard);
                guards.push_back(std::move(proof));
                rules.push_back(std::move(rule));
            }
            if(matchedBindings.size()!=recordFields(bindingOptions)->size())
                fail("R2560","An exact rewrite binding does not occur in any supplied rule condition.",span);

            const auto before=orderedStructureText(target.metadata.at("ordered"),target.names);
            auto edited=rewrite::apply(target.metadata.at("ordered"),rules,stepLimit,[&]{tick(span);});
            const auto after=orderedStructureText(edited.tree,target.names);
            SymbolicValue value;
            if(edited.history.empty())value=workflowStore(std::move(target),span,false);
            else {
                auto transformed=reconstructRewrittenAlgebra(edited.tree,target,span);
                if(transformed.type!=Type::SymbolicElement)
                    fail("R2560","An ordered algebra rewrite must still produce a symbolic algebra element.",span);
                workflowMerge(transformed,target);
                rewrite::annotateDepth(edited.tree);
                transformed.metadata["ordered"]=std::move(edited.tree);
                value=workflowStore(std::move(transformed),span);
                if(value->approximate)fail("R2560","The rewritten algebra expression is outside the exact domain.",span);
            }
            return makeRecord({{"status",edited.status},{"before",before},{"after",after},
                {"history",edited.history.dump()},{"guards",guards.dump()},
                {"blocked_rule",I(edited.blockedRule)},{"blocked_path",edited.blockedPath},
                {"steps",I(edited.history.size())},{"verification",std::string("unchecked")},
                {"value",std::move(value)}},span);
        } catch(const rewrite::Error& error) {
            fail(error.resourceLimit?"R1005":"R2560",error.what(),span);
        } catch(const SymbolicJson::exception&) {
            fail("R2560","The retained algebra rewrite data is malformed.",span);
        }
    }
