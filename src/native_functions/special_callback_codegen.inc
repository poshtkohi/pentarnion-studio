    bool isSpecialCall(const Expr& e) const {
        const auto parameters=algebra::special_math::parameterCount(e.text);
        if (!parameters || e.children.size()!=*parameters+1) return false;
        const auto index=algebra::special_math::argumentFirst(e.text)?0:*parameters;
        const auto type=e.children[index]->type;
        // Preserve the already-generated elementary real and real-array jets.
        return !((e.text=="erf"||e.text=="erfc")&&(scalar(type)||type==Type::RealMatrix));
    }
    std::string specialCall(const Expr& e,std::size_t depth) {
        if (ode_ || third_)
            invalid("Native special functions require a callable host; standalone ODE equations and third derivatives do not yet support this provider.",e.span);
        special_=true;
        const auto count=*algebra::special_math::parameterCount(e.text);
        const auto index=algebra::special_math::argumentFirst(e.text)?0:count;
        const auto& argument=*e.children[index];
        std::string parameters="std::array<S,"+std::to_string(count)+">{";
        for (std::size_t i=0;i<e.children.size();++i) {
            if (i==index) continue;
            if (!scalar(e.children[i]->type)) invalid("Native special-function parameters must be real scalars.",e.span);
            if (!parameters.ends_with("{")) parameters+=",";
            parameters+=expr(e.children[i],depth+1);
        }
        parameters+="}";
        auto call=[&](Type type,const Schema& schema,const std::string& operand,const std::string& params) {
            std::string hash;
            const unsigned kind=type==Type::Complex?1:type==Type::Pentarnion?2:type==Type::Element?3:0;
            if (type==Type::Element) hash=elementDefinition(type,schema)->hash();
            const auto input=scalar(type)?"std::array<S,1>{"+operand+"}":"("+operand+").c";
            const auto expression="host_special_function(host,\""+e.text+"\","+std::to_string(kind)+",\""+hash+"\","+params+","+input+")";
            return scalar(type)?expression+"[0]":typeName(type,schema)+"{"+expression+"}";
        };
        const auto argumentCode=expr(e.children[index],depth+1);
        if (array(argument.type)) {
            const auto schema=arraySchema(argument);
            const auto tagValue=arrayTag(argument.type,schema);
            charge(nativeCoordinateWidth(argument.type,schema));
            return "([&]{const auto sfParameters="+parameters+";return array_map_as<"+std::to_string(tagValue)+">("+argumentCode+",[&](const auto& v){return "+call(cellType(argument.type),schema,"v","sfParameters")+";});}())";
        }
        if (!scalar(argument.type) && argument.type!=Type::Pentarnion && !generic(argument.type))
            invalid("Native special functions require a checked numeric argument.",argument.span);
        return call(argument.type,argument.schema,argumentCode,parameters);
    }
