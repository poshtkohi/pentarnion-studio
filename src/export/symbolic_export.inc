
    static bool exactSymbolicType(Type type) {
        return type==Type::Symbolic||type==Type::SymbolicMatrix||type==Type::SymbolicElement;
    }
    static bool completeSymbolicNumber(const Expr& value) {
        if(value.kind==ExprKind::IntegerLiteral||value.kind==ExprKind::RealLiteral)
            return value.type==Type::Real||value.type==Type::Integer;
        static const std::set<std::string> arithmetic{"+","-","*","/","^",".*","./",".^"};
        static const std::set<std::string> functions{"sqrt","sin","cos","sinh","cosh","exp","log","abs","tan","tanh"};
        const bool node=(value.kind==ExprKind::Group||value.kind==ExprKind::MatrixLiteral||
            ((value.kind==ExprKind::Unary||value.kind==ExprKind::Binary)&&arithmetic.contains(value.text))||
            (value.kind==ExprKind::Call&&functions.contains(value.text)&&value.children.size()==1));
        return node&&std::all_of(value.children.begin(),value.children.end(),
            [](const auto& operand){return completeSymbolicNumber(*operand);});
    }
    std::string symbolicCall(const std::string& operation,std::vector<std::string> args={}) {
        symbolicUsed_=true;
        args.insert(args.begin(),q(operation));
        return helper("symbolic",args);
    }
    void checkExactText(const Expr& argument,bool matrixValue) {
        if(argument.kind!=ExprKind::StringLiteral||argument.text.size()>8192)
            unsupported("Exact symbolic text export requires a bounded closed literal.",argument.span);
        const auto first=argument.text.find_first_not_of(" \t");
        const auto last=argument.text.find_last_not_of(" \t");
        if(first==std::string::npos||(matrixValue&&(argument.text[first]!='['||argument.text[last]!=']')))
            unsupported("Expected closed exact scalar or bracketed matrix text.",argument.span);
        static const std::set<std::string> words{"pi","sqrt","sin","cos","sinh","cosh","exp","log","abs","tan","tanh"};
        for(std::size_t i=0;i<argument.text.size();){
            const auto c=argument.text[i];
            if((c>='a'&&c<='z')||(c>='A'&&c<='Z')){
                const auto start=i++;
                while(i<argument.text.size()&&argument.text[i]>='a'&&argument.text[i]<='z')++i;
                if(!words.contains(argument.text.substr(start,i-start)))
                    unsupported("Exact symbolic text uses a function or constant outside the portable subset.",argument.span);
            }else if((c>='0'&&c<='9')||std::string_view(" +-*/^().\t").find(c)!=std::string_view::npos||
                    (matrixValue&&std::string_view("[],;").find(c)!=std::string_view::npos))++i;
            else unsupported("Exact symbolic text contains a token outside the portable arithmetic subset.",argument.span);
        }
    }
    std::string exactSymbolicArgument(const ExprPtr& value) {
        if(exactSymbolicType(value->type))return expression(value);
        if(!completeSymbolicNumber(*value))
            unsupported("Exact symbolic export currently requires a symbolic value or closed numeric syntax. Lift observed numeric data outside the proof.",value->span);
        if(value->kind==ExprKind::IntegerLiteral||value->kind==ExprKind::RealLiteral)
            return symbolicCall("literal",{q(value->text)});
        if(value->kind==ExprKind::Group)return "("+exactSymbolicArgument(value->children.front())+")";
        if(value->kind==ExprKind::Unary)
            return symbolicCall("unary",{q(value->text),exactSymbolicArgument(value->children.front())});
        if(value->kind==ExprKind::Binary)
            return symbolicCall("binary",{q(value->text),exactSymbolicArgument(value->children[0]),exactSymbolicArgument(value->children[1])});
        if(value->kind==ExprKind::MatrixLiteral)return symbolicMatrix(*value);
        return symbolicCall(value->text,{exactSymbolicArgument(value->children.front())});
    }
    std::string symbolicMatrix(const Expr& value) {
        std::vector<std::string> rows;
        std::size_t at=0;
        for(const auto width:value.rowWidths){
            std::vector<std::string> entries;
            for(std::size_t i=0;i<width;++i)entries.push_back(exactSymbolicArgument(value.children.at(at++)));
            rows.push_back(list(entries,true));
        }
        return symbolicCall("matrix",{list(rows,true)});
    }
    std::optional<std::string> symbolicExpression(const Expr& value) {
        const auto& children=value.children;
        const auto hasSymbolic=std::any_of(children.begin(),children.end(),[](const auto& child){return exactSymbolicType(child->type);});
        if(value.type==Type::SymbolicElement&&!quaternion(value.schema))
            unsupported("Portable exact symbolic elements currently require the built-in Hamilton quaternion table.",value.span);
        if(exactSymbolicType(value.type)){
            switch(value.kind){
            case ExprKind::Reference:
                if(value.type==Type::Symbolic&&value.text=="pi")return symbolicCall("exact",{q("pi")});
                return identifier(value.text);
            case ExprKind::Group: return "("+exactSymbolicArgument(children[0])+")";
            case ExprKind::Binary:
                return symbolicCall("binary",{q(value.text),exactSymbolicArgument(children[0]),exactSymbolicArgument(children[1])});
            case ExprKind::Unary:
                return symbolicCall("unary",{q(value.text),exactSymbolicArgument(children[0])});
            case ExprKind::MatrixLiteral:return symbolicMatrix(value);
            case ExprKind::Index:{
                const auto base=expression(children[0]);
                return symbolicCall("get",{base,selectors(base,{children.begin()+1,children.end()})});
            }
            case ExprKind::Transpose:
                return symbolicCall("transpose",{exactSymbolicArgument(children[0]),boolean(value.text=="'")});
            default:break;
            }
        }
        if(value.kind!=ExprKind::Call||resolvedFunction(value))return std::nullopt;
        if(value.text=="symexact"||value.text=="symexactmatrix") {
            const auto& argument=children[0];
            if(argument->type==Type::String){
                checkExactText(*argument,value.text=="symexactmatrix");
                if(children.size()>1&&children[1]->text!="real")
                    unsupported("Portable exact matrix text currently uses the real domain.",value.span);
                return symbolicCall(value.text=="symexact"?"exact":"exact_matrix",{q(argument->text)});
            }
            return exactSymbolicArgument(argument);
        }
        if(value.text=="symfromcomponents") {
            if(children.size()!=2||children[1]->type!=Type::Algebra||!quaternion(children[1]->schema))
                unsupported("Portable symbolic component construction requires a named Hamilton quaternion declaration.",value.span);
            return symbolicCall("hamilton",{exactSymbolicArgument(children[0])});
        }
        if(value.text=="sympredicate") {
            static const std::set<std::string> relations{"eq","ne","lt","le","gt","ge"};
            if(children.size()<2||children.size()>3||!relations.contains(children[0]->text))
                unsupported("This symbolic predicate has no portable proof adapter.",value.span);
            return symbolicCall("predicate",{q(children[0]->text),exactSymbolicArgument(children[1]),
                children.size()==3?exactSymbolicArgument(children[2]):symbolicCall("literal",{q("0")})});
        }
        if(value.text=="symtruth") {
            if(children.size()!=1)unsupported("Portable symbolic truth requires a checked comparison without runtime bindings.",value.span);
            return symbolicCall("truth",{expression(children[0])});
        }
        if(value.text=="symzero"||value.text=="symcompose"||value.text=="symcomponents"||
           value.text=="symdiff"||value.text=="symjacobian"||hasSymbolic){
            static const std::set<std::string> portable{"symzero","symcompose","symcomponents","symdiff","diff","symjacobian","jacobian",
                "expand","symexpand","simplify","symsimplify","factor","symfactor","subs","symsubs",
                "sqrt","sin","cos","sinh","cosh","exp","log","abs","tan","tanh"};
            if(portable.contains(value.text)){
                std::vector<std::string> args;
                for(const auto& child:children)args.push_back(exactSymbolicArgument(child));
                return symbolicCall(value.text.starts_with("sym")?value.text.substr(3):value.text,std::move(args));
            }
            if(exactSymbolicType(value.type))
                unsupported("No portable exact symbolic adapter for call "+value.text+".",value.span);
        }
        return std::nullopt;
    }
    bool symbolicStatement(const Statement& statement) {
        if(statement.kind!=StatementKind::SymbolicDeclaration)return false;
        if(statement.declaredType==Type::SymbolicElement)
            unsupported("Use a supported exact component constructor for a symbolic Hamilton value.",statement.span);
        for(const auto& name:statement.names){
            emit(identifier(name)+" = "+symbolicCall("symbol",{q(name),boolean(statement.text!="complex")}),statement.span);
            bound_.insert(name);
        }
        return true;
    }

