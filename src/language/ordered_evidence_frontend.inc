    static std::shared_ptr<ValueSchema> orderedEvidenceSchema() {
        auto fields=std::make_shared<ValueSchema>();
        for(const auto* name:{"payload","claim_id","statement","status","algebra","field","reason","witness","residual"})
            fields->fields.push_back({name,Type::String,{}});
        for(const auto* name:{"degree","basis_tuples","work","recomputed_here"})fields->fields.push_back({name,Type::Integer,{}});
        return fields;
    }

    std::optional<Type> checkOrderedEvidenceCall(const ExprPtr& value) {
        const auto& name=value->text;
        if(name!="identity_fixture"&&name!="identity_load"&&name!="identity_save"&&name!="identity_verify"&&
            name!="ranker_data"&&name!="ranker_compare"&&name!="lean_info"&&name!="lean_export"&&name!="lean_check")return {};
        const auto& args=value->children;
        const auto is=[&](std::size_t i,Type type){return i<args.size()&&args[i]->type==type;};
        const auto fields=std::make_shared<ValueSchema>();
        const auto text=[&](std::initializer_list<const char*> names){for(const auto n:names)fields->fields.push_back({n,Type::String,{}});};
        const auto bad=[&] {
            add("E2800","Use checked inputs for "+name+". See the Ordered Mathematical Expressions or Lean Proof Checking Help topics.",value->span);
            return Type::Invalid;
        };
        if(m_options.languageVersion!="0.2"||hasNamedArguments(value))return bad();
        if(name=="ranker_data") {
            if(args.size()!=2||!is(0,Type::String)||args[1]->kind!=ExprKind::StringLiteral||
                (args[1]->text!="training"&&args[1]->text!="heldout"))return bad();
            for(const auto n:{"kind","left","right","token","offsets","roots","coefficients","term_offsets"})
                fields->fields.push_back({n,Type::RealMatrix,{}});
            fields->fields.push_back({"samples",Type::Integer,{}});
            fields->fields.push_back({"context",Type::String,{}});
            if(args[1]->text=="training")fields->fields.push_back({"labels",Type::RealMatrix,{}});
        }else if(name=="ranker_compare") {
            if(args.size()!=4||!is(0,Type::String)||!is(1,Type::RealMatrix)||!is(2,Type::Integer)||!is(3,Type::String))return bad();
            auto stats=std::make_shared<ValueSchema>();
            for(const auto n:{"proven","disproved","unresolved","work","basis_tuples"})
                stats->fields.push_back({n,Type::Integer,{}});
            stats->fields.push_back({"seconds",Type::Real,{}});
            fields->fields={{"baseline",Type::Record,stats},{"model",Type::Record,stats},{"selected",Type::Record,orderedEvidenceSchema()},
                {"budget",Type::Integer,{}},{"path",Type::String,{}}};
        }else if(name=="lean_info") {
            if(!args.empty())return bad();
            text({"status","binary","version","mathlib_revision","support_version","diagnostics"});
            fields->fields.push_back({"installed",Type::Integer,{}});
            fields->fields.push_back({"usable",Type::Integer,{}});
        }else if(name=="lean_export"||name=="identity_save") {
            if(args.size()!=2||!is(0,Type::Record)||!is(1,Type::String))return bad();
            if(name=="identity_save")return Type::Integer;
            text({"claim_id","statement","polarity","source","path","replay"});
        }else if(name=="lean_check"||name=="identity_verify") {
            if(!is(0,Type::Record)||args.size()>2||(args.size()==2&&!is(1,Type::Record)))return bad();
            if(name=="identity_verify") {value->schema=orderedEvidenceSchema();return Type::Record;}
            text({"status","claim_id","polarity","statement","source_sha256","version","support_version",
                "mathlib_revision","assumptions","diagnostics"});
            fields->fields.push_back({"seconds",Type::Real,{}});
        }else {
            if(name=="identity_load"?(args.size()!=1||!is(0,Type::String)):
               (args.size()!=2||!is(0,Type::String)||!is(1,Type::String)))return bad();
            value->schema=orderedEvidenceSchema();
            return Type::Record;
        }
        value->schema=fields;
        return Type::Record;
    }

