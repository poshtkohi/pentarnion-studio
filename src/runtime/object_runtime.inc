    using ObjectClassPtr=std::shared_ptr<const language::ObjectClass>;

    const RecordValue& requireObject(const Value& value,const ObjectClassPtr& expected,SourceSpan span) const {
        const auto* record=std::get_if<RecordValue>(&value);
        if(!record||!(*record)->objectFields||!expected||!language::objectIsA((*record)->objectClass,expected))
            fail("R2830","Object value is incompatible with the checked class or interface.",span);
        return *record;
    }

    Value convertObjectView(const Value& value,const std::shared_ptr<const language::ValueSchema>& schema,SourceSpan span) {
        const auto expected=schema->objectClass.lock();
        const auto& object=requireObject(value,expected,span);
        if(object->objectView==expected)return value;
        auto copy=std::make_shared<RecordData>(*object);
        copy->objectView=expected;
        return RecordValue(std::move(copy));
    }

    void declareObjectType(const language::Statement& statement) {
        if(!statement.objectClass)fail("R2830","Checked class or interface definition is unavailable.",statement.span);
        if(variables_.size()>=options_.maxWorkspaceVariables)
            fail("R1005","The command workspace variable limit was reached.",statement.span);
        auto descriptor=std::make_shared<RecordData>();
        descriptor->objectClass=statement.objectClass;
        descriptor->objectTypeName=true;
        Value value=RecordValue(std::move(descriptor));
        checkFoundationWorkspace(statement.name,value,statement.span);
        variables_.insert_or_assign(statement.name,std::move(value));
    }

    void assignObjectField(const language::Statement& statement) {
        auto found=variables_.find(statement.name);
        const auto view=statement.objectOwner.lock();
        if(found==variables_.end()||!language::objectField(view,statement.text).second)
            fail("R2830","The checked property assignment target is unavailable.",statement.span);
        const auto& original=requireObject(found->second,view,statement.span);
        auto copy=std::make_shared<RecordData>(*original);
        auto fields=std::make_shared<std::map<std::string,Value>>(*original->objectFields);
        const auto property=fields->find(statement.text);
        if(property==fields->end())fail("R2830","The object's checked property is missing.",statement.span);
        property->second=convert(evaluate(*statement.expression),statement.declaredType,statement.span,statement.declaredSchema);
        copy->objectFields=std::move(fields);
        Value replacement=RecordValue(std::move(copy));
        checkFoundationWorkspace(statement.name,replacement,statement.span);
        found->second=std::move(replacement);
        lastValue_=found->second;
        lastName_=statement.name;
    }

    Value readObjectField(const RecordData& object,const Expr& expression) const {
        const auto view=expression.objectClass.lock();
        if(!object.objectFields||!view||!language::objectIsA(object.objectClass,view)||!language::objectField(view,expression.text).second)
            fail("R2830","Use a declared object type to read this property.",expression.span);
        const auto found=object.objectFields->find(expression.text);
        if(found==object.objectFields->end())fail("R2830","The object's checked property is missing.",expression.span);
        return found->second;
    }

    Value evaluateObjectFactory(const Expr& expression,std::size_t depth) {
        const auto type=expression.objectClass.lock();
        const auto span=expression.span;
        if(!type||type->isInterface||(type->isAbstract&&!expression.objectDirect)||!type->constructor)
            fail("R2830","The checked constructor is unavailable or its class is abstract.",span);
        std::vector<Value> arguments;
        arguments.reserve(expression.children.size());
        for(const auto& child:expression.children)arguments.push_back(evaluate(*child,depth+1));
        return callFunction(FunctionValue{type->constructor,{},{}},arguments,span);
    }

    Value evaluateObjectConstruct(const Expr& expression,std::size_t depth) {
        const auto type=expression.objectClass.lock();
        const auto span=expression.span;
        if(!type||type->isInterface||expression.children.size()!=expression.argumentNames.size())
            fail("R2830","The checked object layout is unavailable.",span);
        auto object=std::make_shared<RecordData>();
        object->objectClass=type;
        object->objectView=type;
        auto fields=std::make_shared<std::map<std::string,Value>>();
        std::size_t first=0;
        if(type->base){
            if(expression.children.empty()||!expression.argumentNames.front().empty())
                fail("R2830","The checked constructor did not initialize its base class.",span);
            const auto base=evaluate(*expression.children.front(),depth+1);
            *fields=*requireObject(base,type->base,span)->objectFields;
            first=1;
        }
        if(expression.children.size()-first!=type->fields.size())
            fail("R2830","The checked constructor did not initialize each declared property.",span);
        for(std::size_t n=first;n<expression.children.size();++n){
            const auto& name=expression.argumentNames[n];
            const auto field=type->fields.find(name);
            if(field==type->fields.end()||fields->contains(name))
                fail("R2830","The checked constructor has an invalid or duplicate property initializer.",span);
            const auto& member=field->second.member;
            auto value=convert(evaluate(*expression.children[n],depth+1),member.type,span,member.schema);
            fields->emplace(name,std::move(value));
        }
        if(fields->size()>128)fail("R2830","An object supports at most 128 properties including inherited properties.",span);
        object->objectFields=std::move(fields);
        return RecordValue(std::move(object));
    }

    Value evaluateObjectMethod(const Expr& expression,std::size_t depth) {
        const auto view=expression.objectClass.lock();
        const auto span=expression.span;
        auto method=language::objectMethod(view,expression.text).second;
        if(!view||!method||method->isStatic!=expression.objectStatic)
            fail("R2830","The checked method is unavailable.",span);
        std::vector<Value> arguments;
        arguments.reserve(expression.children.size());
        std::size_t first=0;
        if(!expression.objectStatic){
            if(expression.children.empty())fail("R2830","An instance method requires an object receiver.",span);
            arguments.push_back(evaluate(*expression.children.front(),depth+1));
            const auto& object=requireObject(arguments.front(),view,span);
            if(!expression.objectDirect&&(method->isVirtual||method->isAbstract||view->isInterface))
                method=language::objectMethod(object->objectClass,expression.text).second;
            first=1;
        }
        if(!method||method->isAbstract||!method->function||method->isStatic!=expression.objectStatic)
            fail("R2830","No concrete implementation of the checked method is available.",span);
        for(std::size_t n=first;n<expression.children.size();++n)
            arguments.push_back(evaluate(*expression.children[n],depth+1));
        return callFunction(FunctionValue{method->function,{},{}},arguments,span);
    }
