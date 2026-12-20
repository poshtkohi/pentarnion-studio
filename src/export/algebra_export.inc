    std::map<std::string,algebra::universal::DefinitionPtr> exportedTables_;

    static algebra::universal::DefinitionPtr checkedTable(const std::shared_ptr<const ValueSchema>& schema){
        if(!schema||!schema->algebra||schema->algebra->builtinKind()=="quaternion")return {};
        const auto& definition=schema->algebra;
        if(definition->dimension()==0||definition->dimension()>64||definition->terms().size()>8192)return {};
        return definition;
    }

    static std::string tableKind(Type type,const std::shared_ptr<const ValueSchema>& schema){
        const auto definition=checkedTable(schema);
        if(!definition)return {};
        if(type==Type::Element)return "table:"+definition->hash();
        if(type==Type::ElementMatrix||type==Type::ElementSeries)return "table_array:"+definition->hash();
        return {};
    }

    void rememberTable(const std::shared_ptr<const ValueSchema>& schema){
        if(const auto definition=checkedTable(schema))exportedTables_.try_emplace(definition->hash(),definition);
    }

    std::string tableScalar(const algebra::universal::Definition& definition,const std::string& coefficients)const{
        return helper("table_element",{q(definition.hash()),coefficients});
    }

    std::string tableBasis(const Expr& value)const{
        const auto definition=checkedTable(value.schema);
        if(!definition)unsupported("Unknown portable algebra basis definition.",value.span);
        const auto& basis=definition->basis();
        const auto found=std::find(basis.begin(),basis.end(),value.text);
        if(found==basis.end())unsupported("Unknown portable algebra basis component.",value.span);
        return helper("table_basis",{q(definition->hash()),std::to_string(found-basis.begin())});
    }

    void emitTableRegistration(){
        const auto number=[](double value){
            std::ostringstream text;
            text.imbue(std::locale::classic());
            text<<std::setprecision(17)<<value;
            return text.str();
        };
        const auto vector=[&](const auto& values){
            std::vector<std::string> translated;
            for(const auto& value:values)translated.push_back(number(value));
            return list(translated);
        };
        for(const auto& [hash,definition]:exportedTables_){
            std::vector<std::string> products;
            products.reserve(definition->terms().size());
            for(const auto& term:definition->terms())
                products.push_back(list({std::to_string(term.left),std::to_string(term.right),
                    std::to_string(term.output),number(term.coefficient)}));
            emit(helper("register_table",{q(hash),q(definition->name()),q(definition->builtinKind()),
                std::to_string(definition->dimension()),list(products,true),vector(definition->unit()),
                vector(definition->conjugation()),vector(definition->metric())}));
        }
    }

