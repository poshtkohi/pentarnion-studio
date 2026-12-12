    std::optional<Type> checkConditionalWorkflow(const ExprPtr& value) {
        const auto& name=value->text;
        if(name!="sympredicate"&&name!="symtruth"&&name!="sympiecewise"&&name!="symselect"&&name!="symfeasible")return {};
        const auto count=value->children.size();
        const auto type=[&](std::size_t index){return index<count?value->children[index]->type:Type::Invalid;};
        const auto scalar=[](Type value){
            return value==Type::Symbolic||value==Type::Real||value==Type::Integer||value==Type::String;
        };
        const auto invalid=[&](std::string message){
            add("E2560",std::move(message),value->span);
            return Type::Invalid;
        };
        if(name=="sympredicate") {
            if(count<2||value->children.front()->kind!=ExprKind::StringLiteral)
                return invalid("Use sympredicate(operation, operands...) with a literal operation.");
            const auto& operation=value->children.front()->text;
            if(symbolic::predicate::relation(operation)) {
                if((count!=2&&count!=3)||!scalar(type(1))||(count==3&&!scalar(type(2))))
                    return invalid("A symbolic comparison needs an exact real scalar and an optional exact right side.");
            } else if(operation=="defined") {
                if(count!=2||!scalar(type(1)))return invalid("Use sympredicate(\"defined\", exact_real_scalar).");
            } else if(operation=="algebra_property") {
                if(count!=3||(type(1)!=Type::Algebra&&type(1)!=Type::Element&&type(1)!=Type::SymbolicElement)||
                   value->children[2]->kind!=ExprKind::StringLiteral||
                   !symbolic::predicate::algebraProperty(value->children[2]->text))
                    return invalid("Use sympredicate(\"algebra_property\", algebra, \"property_name\") with a recognized property.");
            } else if(operation=="algebra_property_family") {
                if(count!=4||(type(1)!=Type::SymbolicMatrix&&type(1)!=Type::RealMatrix)||type(2)!=Type::Symbolic||
                   value->children[3]->kind!=ExprKind::StringLiteral||
                   !symbolic::predicate::algebraFamilyProperty(value->children[3]->text))
                    return invalid("Use sympredicate(\"algebra_property_family\", exact_table, parameter, \"commutative|associative|alternative|flexible\").");
            } else if(operation=="not") {
                if(count!=2||type(1)!=Type::Record)
                    return invalid("Symbolic not takes one predicate.");
            } else if(symbolic::predicate::junction(operation)) {
                if(count<3||count>17)
                    return invalid("A symbolic conjunction or disjunction takes 2 to 16 predicates.");
                for(std::size_t i=1;i<count;++i)
                    if(type(i)!=Type::Record)return invalid("Boolean operands must be symbolic predicates.");
            } else return invalid("Unknown symbolic Boolean or comparison operation: "+operation);
        } else if(name=="sympiecewise") {
            if(count<2||count>2*symbolic::predicate::maximumBranches+1)
                return invalid("Use sympiecewise(condition, value, ... [,otherwise]) with 1 to 16 branches.");
            for(std::size_t i=0;i<count/2;++i)
                if(type(2*i)!=Type::Record||!scalar(type(2*i+1)))
                    return invalid("Each symbolic branch needs a predicate and an exact real scalar.");
            if(count%2!=0&&!scalar(type(count-1)))
                return invalid("The otherwise branch must be an exact real scalar.");
        } else {
            const bool hasSettings=name=="symfeasible"&&count==3;
            if((count!=1&&count!=2&&!hasSettings)||type(0)!=Type::Record||
               (count>=2&&type(1)!=Type::Record)||(hasSettings&&type(2)!=Type::Record))
                return invalid("Supply a symbolic conditional record and optional bindings. Only symfeasible accepts box or quantifier settings.");
            if(name=="symtruth")return Type::String;
        }
        auto schema=std::make_shared<ValueSchema>();
        if(name=="symselect") {
            schema->fields.push_back({"status",Type::String,{}});
            schema->fields.push_back({"branch",Type::Integer,{}});
            schema->fields.push_back({"has_value",Type::Integer,{}});
            schema->fields.push_back({"value",Type::Symbolic,{}});
        } else if(name=="symfeasible") {
            for(const auto* field:{"status","execution","evidence","coverage","diagnostic","variable",
                                   "witness_kind","witness","text","data","regions"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"cells","satisfying_cells","undefined_cells","unresolved_cells","projection_complete","region_count",
                                   "parameter_dimension","region_connectivity_complete"})
                schema->fields.push_back({field,Type::Integer,{}});
            schema->fields.push_back({"region_samples",Type::RealMatrix,{}});
        } else {
            for(const auto* field:{"format","data","text"})schema->fields.push_back({field,Type::String,{}});
        }
        value->schema=std::move(schema);
        return Type::Record;
    }

