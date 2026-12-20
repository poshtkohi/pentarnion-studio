    SourceSpan terminateSymbolic(Statement& statement, SourceSpan beginning, SourceSpan last) {
        if(is(";"))return cover(beginning,advance().span);
        if(atEnd()||is("}")||newlineBefore(current())) {
            statement.symbolicEcho=true;
            return cover(beginning,last);
        }
        return terminate(beginning,last);
    }

    void bindDeclaredSymbol(Statement& result, const Token& identifier, Type type,
                            const std::shared_ptr<const ValueSchema>& schema) {
        std::string spelling(text(identifier));
        if(protectedName(identifier)||spelling=="pi"||m_bindings.contains(spelling)) {
            add("E1203","A symbolic name must be a new unprotected identifier.",identifier.span);
            return;
        }
        m_bindings.emplace(spelling,Binding{type,identifier.span,{},{},schema});
        m_result.symbols.push_back({spelling,type,identifier.span,{},{},schema});
        result.names.push_back(std::move(spelling));
    }

    bool requireSymbolicPentarnionContext(SourceSpan span) {
        if(!m_result.program.gammaSource.empty())return true;
        add("E2561", "Select the Pentarnion algebra explicitly with use_algebra(\"A_gamma\", gamma=1); before symbolic Pentarnion declarations or basis products.", span);
        return false;
    }

    bool carriesExplicitSymbolicAlgebra(const ExprPtr& expression) const {
        if(expression->type!=Type::SymbolicElement)return false;
        switch(expression->kind) {
        case ExprKind::Reference: case ExprKind::Member: case ExprKind::Index: case ExprKind::Invoke:
            return true;
        case ExprKind::Call:
            // Explicit constructors select the table independently of the new binding.
            if(expression->text=="symelement"||expression->text=="symfromcomponents")return true;
            if(expression->text=="symexact"&&expression->children.front()->type!=Type::SymbolicElement)return true;
            if(const auto binding=m_bindings.find(expression->text);binding!=m_bindings.end()&&binding->second.type==Type::Function)
                return true;
            break;
        default:
            break;
        }
        return std::any_of(expression->children.begin(), expression->children.end(),
            [this](const ExprPtr& child){return carriesExplicitSymbolicAlgebra(child);});
    }

    void requireExplicitSymbolicElement(const ExprPtr& expression) {
        if(expression->type==Type::SymbolicElement&&!carriesExplicitSymbolicAlgebra(expression))
            add("E2561", "Declare this symbolic algebra element with pentarnion name = ... or element<A> name = ... using a named algebra A.", expression->span);
    }

    bool typedSymbolicDeclarationAhead() const {
        std::size_t nameOffset=1;
        if(is("element")) {
            if(text(peek())!="<"||!nameToken(peek(2))||text(peek(3))!=">")return false;
            nameOffset=4;
        } else if(!is("pentarnion")&&!is("real")&&!is("complex")) {
            return false;
        }
        if(is("real")&&text(peek())=="range")return false;
        const auto& identifier=peek(nameOffset);
        const auto& next=peek(nameOffset+1);
        if(!nameToken(identifier)||text(next)=="=")return false;
        if(next.kind==TokenKind::EndOfFile||text(next)==";"||text(next)=="}")return true;
        const auto end=identifier.span.offset+identifier.span.length;
        return m_source.substr(end,next.span.offset-end).find_first_of("\r\n")!=std::string_view::npos;
    }

    Statement typedSymbolicDeclaration() {
        const auto beginning=current();
        const auto type=declaredTypeName();
        const auto identifier=name();
        Statement result;
        result.kind=StatementKind::SymbolicDeclaration;
        result.declaredType=type==Type::Pentarnion||type==Type::Element?Type::SymbolicElement:Type::Symbolic;
        result.nameSpan=identifier.span;
        result.declaredSchema=m_lastDeclaredSchema;
        if(type==Type::Complex) {
            auto schema=std::make_shared<ValueSchema>();
            schema->symbolicComplex=true;
            result.declaredSchema=std::move(schema);
            result.text="complex";
        }
        if((type!=Type::Element||result.declaredSchema)&&
           (type!=Type::Pentarnion||requireSymbolicPentarnionContext(beginning.span)))
            bindDeclaredSymbol(result,identifier,result.declaredType,result.declaredSchema);
        result.span=terminateSymbolic(result,beginning.span,identifier.span);
        result.symbolicEcho=false;
        return result;
    }

    Statement symbolicDeclaration() {
        const auto beginning=advance();
        Statement result;
        result.kind=StatementKind::SymbolicDeclaration;
        std::vector<Token> identifiers;
        while(!is(";")&&!atEnd()&&!newlineBefore(current())&&!is("}")&&!is("real")&&!is("complex")) {
            identifiers.push_back(name());
            if(is(","))advance();
        }
        result.text=is("complex")?"complex":"real";
        auto last=identifiers.empty()?beginning.span:identifiers.back().span;
        if(is("real")||is("complex"))last=advance().span;
        if(identifiers.empty())add("E2560","Declare one or more symbols, for example syms x y real;",beginning.span);
        for(const auto& identifier:identifiers) {
            auto schema=std::make_shared<ValueSchema>();
            schema->symbolicComplex=result.text=="complex";
            bindDeclaredSymbol(result,identifier,Type::Symbolic,schema);
        }
        result.span=terminateSymbolic(result,beginning.span,last);
        result.symbolicEcho=false;
        return result;
    }

    Statement explicitSymbolicDeclaration() {
        const auto beginning=current();
        const auto type=declaredTypeName();
        const auto identifier=name();
        const std::string spelling(text(identifier));
        expect("=");
        auto value=initializer();
        const auto actual=check(value);
        if(actual!=Type::Invalid&&actual!=type&&!precisionScalarAssignable(actual,type))
            add("E2560",precisionScalarType(type)?
                "Use the declared precision constructor or an exact integer widening.":
                "The initializer must have the declared symbolic type. Use symexact for exact numeric literals.",value->span);
        requireExplicitSymbolicElement(value);
        if(protectedName(identifier)||m_bindings.contains(spelling))
            add("E1203","A symbolic declaration requires a new unprotected identifier.",identifier.span);
        else {
            m_bindings.emplace(spelling,Binding{type,identifier.span,{},{},value->schema});
            m_result.symbols.push_back({spelling,type,identifier.span,{},{},value->schema});
        }
        Statement result;
        result.kind=StatementKind::Declaration;
        result.name=spelling;
        result.nameSpan=identifier.span;
        result.expression=value;
        result.declaredType=type;
        result.declaredSchema=value->schema;
        result.span=terminateSymbolic(result,beginning.span,value->span);
        return result;
    }

    std::optional<Type> checkWorkflowBinary(const ExprPtr& value, Type left, Type right) {
        if(!symbolicType(left)&&!symbolicType(right))return {};
        const auto scalar=[](Type t){return scalarType(t)||t==Type::Symbolic||t==Type::Complex||precisionScalarType(t);};
        const auto matrix=[](Type t){return t==Type::SymbolicMatrix||t==Type::RealMatrix;};
        const auto setDomain=[&]{
            auto schema=std::make_shared<ValueSchema>();
            for(const auto& child:value->children)
                if(child->type==Type::Complex||complexPrecisionType(child->type)||
                   (child->schema&&child->schema->symbolicComplex))schema->symbolicComplex=true;
            value->schema=std::move(schema);
        };
        const auto element=[](Type t){return t==Type::SymbolicElement||t==Type::Pentarnion||t==Type::Element;};
        const auto& op=value->text;
        auto bad=[&] {
            add("E2560","Unsupported symbolic operands for '"+op+"'.",value->span);
            return Type::Invalid;
        };
        const bool precise=precisionScalarType(left)||precisionScalarType(right);
        if(precise&&left!=Type::Symbolic&&right!=Type::Symbolic&&scalar(left)&&scalar(right)) {
            const bool point=pointScalarType(left)||pointScalarType(right);
            const bool complex=left==Type::Complex||right==Type::Complex||
                complexPrecisionType(left)||complexPrecisionType(right);
            const bool exact=left!=Type::Real&&right!=Type::Real&&left!=Type::Complex&&right!=Type::Complex;
            if(!point&&!exact)
                return bad();
            const bool equality=op=="=="||op=="!="||op=="~=";
            const bool ordered=op=="<"||op=="<="||op==">"||op==">=";
            if(equality||(ordered&&!complex))return Type::Integer;
            if(op!="+"&&op!="-"&&op!="*"&&op!="/"&&op!="^")return bad();
            if(point) {
                setDomain();
                return complex?Type::MpComplex:Type::MpReal;
            }
            if(op=="^"&&right!=Type::Integer&&right!=Type::BigInteger)return bad();
            if(complex) {
                setDomain();
                return Type::GaussianRational;
            }
            if(op=="^") {
                if(const auto exponent=signedLiteral(value->children[1]);!exponent||*exponent<0)
                    return Type::Rational;
            }
            return op=="/"||left==Type::Rational||right==Type::Rational?Type::Rational:Type::BigInteger;
        }
        if(matrix(left)||matrix(right)) {
            if((matrix(left)||scalar(left))&&(matrix(right)||scalar(right))&&
               (op=="+"||op=="-"||op=="*"||op==".*"||((op=="/"||op=="./"||op==".^")&&scalar(right)))) {
                setDomain();
                return Type::SymbolicMatrix;
            }
            return bad();
        }
        if(element(left)||element(right)) {
            if(left==Type::Complex||right==Type::Complex||complexPrecisionType(left)||complexPrecisionType(right)||(!element(left)&&!scalar(left))||(!element(right)&&!scalar(right))||
               (op!="+"&&op!="-"&&op!="*"&&!(op=="/"&&scalar(right))&&!(op=="^"&&right==Type::Integer)))
                return bad();
            if((left==Type::Pentarnion||right==Type::Pentarnion)&&!requireSymbolicPentarnionContext(value->span))
                return Type::Invalid;
            value->schema=element(left)?value->children[0]->schema:value->children[1]->schema;
            return Type::SymbolicElement;
        }
        if(scalar(left)&&scalar(right)&&(op=="+"||op=="-"||op=="*"||op=="/"||op=="^"||
                op==".*"||op=="./"||op==".^")) {
            setDomain();
            return Type::Symbolic;
        }
        return bad();
    }

    static bool advancedReportExpression(const ExprPtr& value) {
        if (!value || value->type != Type::Record || !value->schema) return false;
        const auto has = [&](std::string_view name) {
            return std::any_of(value->schema->fields.begin(), value->schema->fields.end(),
                [&](const auto& field) { return field.name == name && field.type == Type::String; });
        };
        return has("caputo_descriptor") || (has("execution") && has("graph") && has("latex") && has("text"));
    }

#include "symbolic_predicate_frontend.inc"
    std::optional<Type> checkWorkflowCall(const ExprPtr& value) {
        if(m_options.languageVersion!="0.2")return {};
        const auto& n=value->text;
        const auto count=value->children.size();
        const auto arg=[&](std::size_t i){return i<count?value->children[i]->type:Type::Invalid;};
        const auto supported=[](Type t){return t==Type::Symbolic||t==Type::SymbolicMatrix||t==Type::SymbolicElement||t==Type::SymbolicEquation||t==Type::SymbolicModel;};
        auto typed=[&](Type result,bool valid,std::string message) {
            if(!valid) {
                add("E2560",std::move(message),value->span);
                return Type::Invalid;
            }
            return result;
        };
        const auto a=arg(0);
        const auto b=arg(1);
        if(const auto precision=precisionScalarKind(n);precision!=Type::Invalid) {
            const auto exactInteger=[](Type t){return t==Type::Integer||t==Type::BigInteger;};
            const auto exact=[](Type t){return t==Type::String||t==Type::Symbolic||
                t==Type::Integer||t==Type::BigInteger||t==Type::Rational;};
            if(precision==Type::BigInteger||precision==Type::Rational) {
                const bool pair=precision==Type::Rational&&count==2&&exactInteger(a)&&exactInteger(b);
                return typed(precision,(count==1&&exact(a))||pair,
                    "Use bigint(exact_scalar) or rational(exact_scalar) with exact source text. Use rational(numerator,denominator) for integer operands.");
            }
            if(precision==Type::GaussianRational) {
                const auto rationalCoordinate=[](Type t){
                    return t==Type::Integer||t==Type::BigInteger||t==Type::Rational;
                };
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=true;
                value->schema=std::move(schema);
                return typed(precision,(count==1&&(exact(a)||a==Type::GaussianRational))||
                    (count==2&&rationalCoordinate(a)&&rationalCoordinate(b)),
                    "Use gaussian_rational(exact_source) or gaussian_rational(real_rational,imaginary_rational).");
            }
            const bool input=exact(a)||a==Type::Real||a==Type::MpReal||
                (precision==Type::MpComplex&&(a==Type::Complex||complexPrecisionType(a)));
            if(precision==Type::MpComplex) {
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=true;
                value->schema=std::move(schema);
            }
            return typed(precision,input&&b==Type::Integer&&(count==2||(count==3&&arg(2)==Type::String)),
                "Use mpreal(value,digits[,rounding]) or mpcomplex(value,digits[,rounding]).");
        }
        if(auto type=checkConditionalWorkflow(value))return *type;
        if(n=="symrule") {
            if((count!=2&&count!=3)||a!=Type::String||b!=Type::String||(count==3&&arg(2)!=Type::Record))
                return typed(Type::Record,false,"Use symrule(pattern,replacement[,options(name=...,requires=...,when=...)]).");
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"format","name","pattern","replacement","requires"})
                schema->fields.push_back({field,Type::String,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(n=="symrewrite") {
            auto valid=count>=2&&count<=18&&a==Type::SymbolicElement;
            for(std::size_t i=1;i<count;++i)valid=valid&&arg(i)==Type::Record;
            if(!valid)return typed(Type::Record,false,"Use symrewrite(symbolic_element,rule[,other_rules][,options(max_steps=...,bindings=...)]).");
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"status","before","after","history","guards","blocked_path","verification"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"steps","blocked_rule"})
                schema->fields.push_back({field,Type::Integer,{}});
            schema->fields.push_back({"value",Type::SymbolicElement,value->children.front()->schema});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(n=="symadvanced" || n=="sympoly" || n=="symstructure") {
            if(a!=Type::String || value->children.front()->kind!=ExprKind::StringLiteral || count>12)
                return typed(Type::Record,false,"An advanced symbolic call needs a literal operation name and at most 11 operands/options.");
            const auto& operation=value->children.front()->text;
            const auto shape=symbolic::advancedShape(n,operation);
            if(!shape)
                return typed(Type::Record,false,"Unknown advanced symbolic operation: "+operation);
            const auto structureLimit=operation=="quadratic_basis_change"||operation=="algebraic_basis_change"||
                symbolic::isomorphismOperation(operation)?4u:3u;
            if((n=="sympoly" && (count<3||count>4)) ||
               (n=="symstructure" && (count<2||count>structureLimit||b!=Type::Algebra)))
                return typed(Type::Record,false,n=="sympoly" ?
                    "Use sympoly(operation,input,variables[,options])." :
                    "Use symstructure(operation,algebra[,point]).");
            if(operation=="quadratic_basis_change"&&(count!=4||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record))
                return typed(Type::Record,false,"Use symstructure(\"quadratic_basis_change\", algebra, exact_basis, options(radicand=...,embedding=...)).");
            if(operation=="algebraic_basis_change"&&(count!=4||
               (arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::RealMatrix)||arg(3)!=Type::Record))
                return typed(Type::Record,false,"Use symstructure(\"algebraic_basis_change\", algebra, exact_basis, options(generator=a,modulus=f)).");
            if(operation=="algebraic_table"&&(count!=4||(b!=Type::SymbolicMatrix&&b!=Type::RealMatrix)||
               arg(2)!=Type::Symbolic||arg(3)!=Type::Record))
                return typed(Type::Record,false,"Use sympoly(\"algebraic_table\", products, a, options(modulus=f)).");
            if(n=="sympoly"&&(operation=="certified_history_delay_events"||operation=="certified_polynomial_delay_events"||
               operation=="certify_neutral_delay"||operation=="certify_retarded_delay")) {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly with an exact delay field, present symbols and options.");
            }
            if(n=="sympoly"&&operation=="certified_delay_events"&&
               (count!=4||(b!=Type::SymbolicMatrix&&b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::Rational&&b!=Type::BigInteger)||
                arg(2)!=Type::Symbolic||arg(3)!=Type::Record))
                return typed(Type::Record,false,"Use sympoly(\"certified_delay_events\",exact_lag,t,options(lower=...,upper=...,sources=...)).");
            if(n=="sympoly"&&symbolic::parametricRootPartition(operation)&&
               ((count!=3&&count!=4)||(b!=Type::SymbolicMatrix&&b!=Type::RealMatrix)||
                (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||(count==4&&arg(3)!=Type::Record)))
                return typed(Type::Record,false,"Use sympoly(operation, coefficient_column, t_or_parameter_column[,options(rhs=point)]).");
            if(operation=="search_isomorphism"&&(count!=4||arg(2)!=Type::Algebra||arg(3)!=Type::Record))
                return typed(Type::Record,false,"Use symstructure(\"search_isomorphism\",source_algebra,target_algebra,options(scope=...)).");
            if(operation=="verify_isomorphism"&&(count!=4||arg(2)!=Type::Algebra||arg(3)!=Type::SymbolicMatrix))
                return typed(Type::Record,false,"Use symstructure(\"verify_isomorphism\",source_algebra,target_algebra,exact_matrix).");
            if(n=="symstructure"&&operation=="basis_change"&&
               (count!=3||(arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::RealMatrix)))
                return typed(Type::Record,false,"Use symstructure(\"basis_change\", algebra, exact_rational_matrix).");
            if(n=="symstructure"&&symbolic::generatedStructureSpace(operation)&&
               (count!=3||(arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::RealMatrix)))
                return typed(Type::Record,false,"Generated algebra spaces require a rational seed matrix with one row per ambient basis vector.");
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph"})
                schema->fields.push_back({field,Type::String,{}});
            schema->fields.push_back({"has_value",Type::Integer,{}});
            const auto kind=n=="symadvanced"&&operation=="integrate"&&b==Type::SymbolicElement?
                Type::SymbolicElement:*shape==symbolic::AdvancedShape::Matrix?Type::SymbolicMatrix:Type::Symbolic;
            schema->fields.push_back({"value",kind,kind==Type::SymbolicElement?value->children[1]->schema:nullptr});
            if(operation=="discover_polynomial_connections"||operation=="certify_generalized_hopf"||operation=="certify_double_hopf"||
               operation=="certify_directional_escape") {
                const bool connection=operation=="discover_polynomial_connections";
                const bool doubleHopf=operation=="certify_double_hopf";
                const bool hopf=doubleHopf||operation=="certify_generalized_hopf";
                if((count!=4&&(!connection||count!=3))||(count==4&&arg(3)!=Type::Record)||
                   (b!=Type::SymbolicMatrix&&b!=Type::Symbolic)||
                   (arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::Symbolic))
                    return typed(Type::Record,false,"Use an exact field, state coordinates and certificate options.");
                schema->fields.push_back({"outcome",Type::String,{}});
                if(connection) {
                    for(const auto* name:{"connection_type","connections"})schema->fields.push_back({name,Type::String,{}});
                    for(const auto* name:{"connection_count","axis"})schema->fields.push_back({name,Type::Integer,{}});
                } else if(doubleHopf) {
                    schema->fields.push_back({"torus_stability",Type::String,{}});
                    schema->fields.push_back({"hopf_certified",Type::Integer,{}});
                    for(const auto* name:{"modal_frequencies_squared","torus_radial_jacobian","pure_mode_transition_parameters"})
                        schema->fields.push_back({name,Type::SymbolicMatrix,{}});
                } else if(hopf) {
                    for(const auto* name:{"stable_branch","unstable_branch"})schema->fields.push_back({name,Type::String,{}});
                    for(const auto* name:{"hopf_certified","transverse_dimension"})schema->fields.push_back({name,Type::Integer,{}});
                    for(const auto* name:{"switch_parameters","cycle_radii_squared"})
                        schema->fields.push_back({name,Type::SymbolicMatrix,{}});
                } else {
                    for(const auto* name:{"chart_rhs","face_certificates"})
                        schema->fields.push_back({name,Type::String,{}});
                    for(const auto* name:{"invariant_box_verified","clock_power","failed_face"})
                        schema->fields.push_back({name,Type::Integer,{}});
                    schema->fields.push_back({"radial_bounds",Type::SymbolicMatrix,{}});
                }
            }
            if(operation=="certify_planar_hopf") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_planar_hopf\",F,X,options(parameter=mu,point=x0,parameter_value=a)).");
                for(const auto* field:{"hopf_certified","cycle_parameter_direction"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"hopf_status","criticality","cycle_stability"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="search_dynamics_sos") {
                if((count!=3&&count!=4)||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Supply an exact polynomial field and its real coordinate column.");
                for(const auto* field:{"iterations_used","certificate_rank"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","margin","level","radius","periodic_exclusion","lyapunov_gram_basis",
                                       "decay_gram_basis","ball_multiplier_gram_basis"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"barrier","lie_derivative"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"lyapunov_gram","decay_gram","ball_multiplier_gram"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="search_affine_sdp"||operation=="search_sos") {
                const bool sos=operation=="search_sos";
                if((count!=3&&count!=4)||(sos?(b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::Real):
                   b!=Type::SymbolicMatrix)||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Supply an exact polynomial or symmetric affine pencil and real coordinates.");
                for(const auto* field:{"iterations_used","certificate_rank"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","certificate_pivots","primal_point","gram_basis"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="quartic_sos") {
                if((count!=3&&count!=4)||(b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::Real)||
                   arg(2)!=Type::SymbolicMatrix||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"quartic_sos\",f,[x],options(bits=32)).");
                for(const auto* field:{"coverage_complete","rational_gram"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"sos_status","gram_feasible_kind"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="affine_sdp_line") {
                if((count!=3&&count!=4)||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"affine_sdp_line\",pencil,[t],options(...)).");
                for(const auto* field:{"feasible","coverage_complete","has_lower","has_upper","has_optimal_interval"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"feasible_kind","solution_status"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="poisson_structure"||operation=="poisson_synthesize") {
                if(operation=="poisson_synthesize") {
                    if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                        return typed(Type::Record,false,"Use sympoly(\"poisson_synthesize\",field,coordinates,options(hamiltonian=H[,casimir=C])).");
                    schema->fields.push_back({"synthesis_status",Type::String,{}});
                    for(const auto* field:{"unique_in_family","free_multiplier","constant_family_dimension","potential_family_dimension"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"multiplier",Type::Symbolic,{}});
                    schema->fields.push_back({"constant_directions",Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"casimir_potential",Type::Symbolic,{}});
                    schema->fields.push_back({"potential_directions",Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"normalization_guard",Type::Symbolic,{}});
                    schema->fields.push_back({"rank_two_frame",Type::SymbolicMatrix,{}});
                    for(const auto* key:{"searched_frames","searched_hamiltonians","block_count","generic_rank","failed_block"})
                        schema->fields.push_back({key,Type::Integer,{}});
                } else if((count!=3&&count!=4)||(b!=Type::SymbolicMatrix&&b!=Type::RealMatrix)||
                          arg(2)!=Type::SymbolicMatrix||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"poisson_structure\", tensor, coordinates, options(...)).");
                for(const auto* field:symbolic::poissonMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:symbolic::poissonStatuses)
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:symbolic::poissonCounts)
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"hamiltonian",Type::Symbolic,{}});
            }
            if(symbolic::planarMultiplierOperation(operation)) {
                if(b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Supply an exact planar field, two declared real coordinates and optional degree.");
                for(const auto* field:{"degree","basis_count","potential_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"potentials",Type::SymbolicMatrix,{}});
            }
            if(operation=="certified_history_delay_events") {
                for(const auto* field:{"event_count","unresolved_count","excluded_slab_source_pairs","steps_attempted",
                                       "trajectory_complete","coverage_complete","post_zero_slabs","lag_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"proof_report",Type::String,{}});
            }
            if(operation=="certify_neutral_delay"||operation=="certify_retarded_delay") {
                for(const auto* field:{"trajectory_complete","slab_count","lag_count","failed_attempts","state_count","history_piece_count","dense_expression_count","analytic","symbolic_startup","post_zero_slabs","value_truncated",
                    "event_count","event_crossing_count","event_grazing_count","event_jet_count","event_one_sided_count","event_invariants_verified","event_excluded_pairs","event_unresolved_pairs","event_coverage_complete","event_report_truncated"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"proved_until",Type::String,{}});
                schema->fields.push_back({"scope",Type::String,{}});
            }
            if(operation=="certified_polynomial_delay_events") {
                for(const auto* field:{"witness_verified","prescribed_history_used","continuation_used","lag_count","branch_pattern_count","neutral_witness"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certified_delay_events"||operation=="certified_polynomial_delay_events") {
                schema->fields.push_back({"scope",Type::String,{}});
                for(const auto* field:{"event_count","continuous_contact_count","ordering_groups","overlap_groups","invalid_lag_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="match_rational_ansatz") {
                if(count!=4||b!=Type::SymbolicMatrix||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"match_rational_ansatz\",A,variables,options(target=...)).");
                for(const auto* field:{"outcome","domain_conditions","word_labels"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"rank","free_count","coefficient_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_affine_connection") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_affine_connection\",F,X,options(start=A,finish=B)).");
                for(const auto* field:{"connection_type","outcome","segment_parameter"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"endpoint_equilibria_verified","path_identity_verified","interior_equilibria",
                                       "start_vanishing_order","finish_vanishing_order","direction"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"segment_path",Type::SymbolicMatrix,{}});
                schema->fields.push_back({"segment_speed",Type::Symbolic,{}});
            }
            if(operation=="verify_rational_connection") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly with exact autonomous equations, states and rational connecting path options.");
                for(const auto* field:{"connection_type","outcome"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"path_domain_verified","path_identity_verified","endpoint_equilibria_verified",
                                       "start_planar_saddle","end_planar_saddle"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="geodesic_field") {
                if(count!=4||b!=Type::SymbolicMatrix||
                   (arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::Symbolic)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly with an exact metric, coordinate symbols and velocity options.");
                schema->fields.push_back({"state_count",Type::Integer,{}});
                schema->fields.push_back({"metric_speed_verified",Type::Integer,{}});
                schema->fields.push_back({"speed_squared",Type::String,{}});
            }
            if(operation=="curve_geometry") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Symbolic)
                    return typed(Type::Record,false,"Use sympoly(\"curve_geometry\",[X;Y;Z],t).");
                for(const auto* field:symbolic::curveGeometryMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:symbolic::curveGeometryScalars)
                    schema->fields.push_back({field,Type::Symbolic,{}});
                schema->fields.push_back({"curve_status",Type::String,{}});
            }
            if(operation=="surface_geometry") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use sympoly(\"surface_geometry\",embedding,[u;v]).");
                for(const auto* field:symbolic::surfaceGeometryMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:symbolic::surfaceGeometryScalars)
                    schema->fields.push_back({field,Type::Symbolic,{}});
                schema->fields.push_back({"surface_status",Type::String,{}});
            }
            if(operation=="metric_geometry") {
                if((count!=3&&count!=4)||b!=Type::SymbolicMatrix||
                   (arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::Symbolic)||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"metric_geometry\", metric, ordered_coordinates[,options(...) ]).");
                for(const auto* field:symbolic::metricGeometryMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"dimension","flat","transport_verified","chart_inverse_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"determinant","scalar_curvature"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
            }
            if(symbolic::parametricRootPartition(operation)) {
                schema->fields.push_back({"rational_samples",Type::SymbolicMatrix,{}});
                for(const auto* key:{"sample_checks","parameter_count","unresolved_regions","feasibility_complete"})
                    schema->fields.push_back({key,Type::Integer,{}});
                schema->fields.push_back({"specialized",Type::Integer,{}});
                schema->fields.push_back({"cell_count",Type::Integer,{}});
            }
            if(symbolic::exactMatrixOperation(operation)) {
                for(const auto* field:symbolic::exactMatrixFields)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"rank","nullity","left_nullity"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"solution_kind","coefficient_domain","radicand","generator_embedding"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="search_isomorphism") {
                schema->fields.push_back({"search_scope",Type::String,{}});
                schema->fields.push_back({"tested_nodes",Type::Integer,{}});
                schema->fields.push_back({"max_nodes",Type::Integer,{}});
            }
            if(symbolic::isomorphismOperation(operation)) {
                for(const auto* field:{"inverse","witness"})schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"outcome","determinant","unit_check","source_algebra_id","target_algebra_id"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"invertible","products_verified","first_failed_left","first_failed_right"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(n=="symstructure"&&symbolic::orderedStructureSolve(operation)) {
                if(count!=3||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symstructure(\"solve_left\" or \"solve_right\",A,options(multiplier=p,rhs=b)).");
                for(const auto* field:{"has_solution","rank","nullity"})schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"solve_kind","side","algebra_id"})schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"operator_matrix","nullspace","left_witness"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"witness_pairing",Type::Symbolic,{}});
            }
            if(n=="symstructure"&&operation=="basis_dimensions") {
                if(count!=3||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use symstructure(\"basis_dimensions\",algebra,exact_exponents).");
                for(const auto* field:{"structure_terms_checked","non_dimensionless_terms","dimensionless_compatible"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(n=="symstructure"&&operation=="polynomial_multiplication_family") {
                if(count!=3||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symstructure(\"polynomial_multiplication_family\", A, options(parameter=t, first=P, second=Q)).");
                for(const auto* field:{"dimension","family_degree","first_nonzero_associator_order","associative_root_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"associativity_status","commutativity_status","unit_status","joint_status"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(n=="symstructure"&&operation=="associative_deformation") {
                if(count!=3||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use symstructure(\"associative_deformation\", algebra, exact_direction).");
                for(const auto* field:{"dimension","linear_rank","has_correction","obstruction_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","algebra_id"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"base_defect","first_order_defect","second_order_defect","left_witness"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"witness_pairing",Type::Symbolic,{}});
            }
            if(n=="symstructure"&&operation=="subspace_closure") {
                if(count!=3||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symstructure(\"subspace_closure\", algebra, options(chart=...,pivots=...,kind=...)).");
                for(const auto* field:{"ambient_dimension","subspace_dimension"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"algebra_id","space_kind","closure_status"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(n=="symstructure"&&operation=="coordinate_spaces") {
                if(count!=3||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symstructure(\"coordinate_spaces\", algebra, options(dimension=k,kind=...)).");
                for(const auto* field:{"ambient_dimension","subspace_dimension","candidate_count","space_count","excluded_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"algebra_id","space_kind"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(n=="symstructure"&&symbolic::algebraTensorOperation(operation)) {
                if(count==3&&arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symstructure(tensor_operation, algebra[, options(left=...,right=...)]).");
                for(const auto* field:symbolic::algebraTensorCounts)
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:symbolic::algebraTensorLabels)
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="quadratic_basis_change"||symbolic::algebraicTableOperation(operation)) {
                for(const auto* field:symbolic::quadraticBasisFields)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"invertible","rank","products_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","coefficient_domain","generator_embedding"})
                    schema->fields.push_back({field,Type::String,{}});
                if(operation=="quadratic_basis_change")
                    schema->fields.push_back({"radicand",Type::String,{}});
                else {
                    schema->fields.push_back({"field_degree",Type::Integer,{}});
                    schema->fields.push_back({"irreducibility",Type::String,{}});
                    schema->fields.push_back({"product",Type::SymbolicMatrix,{}});
                }
            }
            if(operation=="rational_system_cases") {
                if(count!=4||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"rational_system_cases\", matrix, parameters, options(rows=...,columns=...)).");
                for(const auto* field:{"generic_rank","specialized_rank","case_count","unresolved_feasibility_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"domain_status","coefficient_domain"})
                    schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"row_multipliers",Type::SymbolicMatrix,{}});
            }
            if(operation=="field_ideal") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply exact polynomials, the coefficient generator, and options(modulus=f,parameters=X,mode=...).");
                for(const auto* field:{"field_degree","prime","basis_count","membership_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"mode","coefficient_domain"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"basis","multiplicities"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"unit",Type::Symbolic,{}});
            }
            if(operation=="algebraic_tensor") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"algebraic_tensor\", input_column, a, options(modulus=f,shape=S,mode=...,axes=X)).");
                for(const auto* field:{"field_degree","group_size"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"generator_embedding","mode"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"tensor_shape","coefficients"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="algebraic_system_cases") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply exact input, a declared generator, and options(modulus=f,parameters=X,lower=l,upper=u).");
                for(const auto* field:{"generic_rank","specialized_rank","case_count","unresolved_feasibility_count",
                                       "field_degree","source_field_degree","specialization_field_degree"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"domain_status","coefficient_domain","generator_embedding","specialized_system",
                                       "specialization_embedding_status"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"row_multipliers","specialization_generator_image"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(n=="sympoly"&&symbolic::polynomialFactorOperation(operation)) {
                schema->fields.push_back({"unit",Type::Symbolic,{}});
                schema->fields.push_back({"multiplicities",Type::SymbolicMatrix,{}});
                schema->fields.push_back({"factor_count",Type::Integer,{}});
                schema->fields.push_back({"method",Type::String,{}});
            }
            if(operation=="algebraic_embed"||operation=="algebraic_invariants"||operation=="algebraic_compositum") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply exact input, a declared generator, and options(modulus=coefficients).");
                schema->fields.push_back({"field_degree",Type::Integer,{}});
                if(operation=="algebraic_embed") {
                    schema->fields.push_back({"target_field_degree",Type::Integer,{}});
                    schema->fields.push_back({"embedding_status",Type::String,{}});
                    schema->fields.push_back({"embedding_method",Type::String,{}});
                    schema->fields.push_back({"generator_image",Type::SymbolicMatrix,{}});
                } else if(operation=="algebraic_compositum") {
                    for(const auto* field:{"modulus","source_image","target_image","complex_box"})
                        schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                    for(const auto* field:{"root_kind","lower","upper"})
                        schema->fields.push_back({field,Type::String,{}});
                    schema->fields.push_back({"primitive_multiplier",Type::Integer,{}});
                } else {
                    schema->fields.push_back({"minimal_polynomials",Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"characteristic_polynomials",Type::SymbolicMatrix,{}});
                }
            }
            if(operation=="algebraic_field"||operation=="algebraic_matrix") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply exact input, a declared generator, and options(modulus=coefficients).");
                schema->fields.push_back({"complex_root_index",Type::Integer,{}});
                schema->fields.push_back({"field_degree",Type::Integer,{}});
                schema->fields.push_back({"irreducibility",Type::String,{}});
                if(operation=="algebraic_field") {
                    schema->fields.push_back({"coefficient_domain",Type::String,{}});
                    schema->fields.push_back({"generator_embedding",Type::String,{}});
                }
            }
            if(n=="symadvanced"&&operation=="multilinear_words") {
                if((count!=2&&count!=3)||b!=Type::Integer||(count==3&&arg(2)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"multilinear_words\", degree[,options(permutations=...,identities=...)]).");
                for(const auto* field:{"degree","word_count","identity_count","identity_rank","quotient_dimension","has_projection"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"permutations","word_labels"})
                    schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"projection",Type::SymbolicMatrix,{}});
            }
            if(operation=="hypergeometric_series") {
                const auto parameters=[](Type type) {
                    return type==Type::Symbolic||type==Type::Integer||type==Type::String||
                           type==Type::SymbolicMatrix||type==Type::RealMatrix;
                };
                if((count!=3&&count!=4)||!parameters(b)||!parameters(arg(2))||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"hypergeometric_series\",upper,lower[,options(order=N)]) with exact rational lists.");
                for(const auto* field:{"outcome","equation","recurrence","compatibility_residual","convergence"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"order","resonance_count","obstruction_index","free_count","polynomial_degree","verified_orders"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="fuchsian_matrix_monodromy") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use symadvanced(\"fuchsian_matrix_monodromy\",path,poles,residue_blocks).");
                schema->fields.push_back({"outcome",Type::String,{}});
                for(const auto* field:{"pole_count","edge_count","bad_pole","bad_edge","matrix_order","nilpotence_index"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"winding_numbers","imaginary_value"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="fuchsian_monodromy") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use symadvanced(\"fuchsian_monodromy\", exact_path, exact_poles).");
                for(const auto* field:{"outcome","multiplier"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"pole_count","edge_count","bad_pole","bad_edge"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"total_turns","multiplier_order"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                schema->fields.push_back({"winding_numbers",Type::SymbolicMatrix,{}});
            }
            if(operation=="gauss_series") {
                const auto scalar=[](Type type) {
                    return type==Type::Symbolic||type==Type::Integer||type==Type::String;
                };
                if((count!=4&&count!=5)||!scalar(b)||!scalar(arg(2))||!scalar(arg(3))||
                   (count==5&&arg(4)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"gauss_series\",a,b,c[,options(order=N)]) with exact rationals.");
                for(const auto* field:{"outcome","equation","recurrence","compatibility_residual"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"order","resonance_index","free_starts_at","polynomial_degree","free_polynomial_degree","verified_orders"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_periodic_curve") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_periodic_curve\",F,[x;y;z;...],options(graph=G)).");
                for(const auto* field:{"outcome","method","direction","time_direction","stability","proof_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_exists","invariance_verified","nonplanar_proved","ambient_dimension",
                                       "transverse_certified","visited_cells","working_precision_bits","has_binary64_period"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"period_lower","period_upper"})
                    schema->fields.push_back({field,Type::Real,{}});
            }
            if(operation=="classify_affine_linear_orbits") {
                if(count!=3||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,"Use sympoly(\"classify_affine_linear_orbits\",F,X) with exact field and state columns.");
                for(const auto* key:{"outcome","entry_order","proof_report"})
                    schema->fields.push_back({key,Type::String,{}});
                for(const auto* key:{"state_count","coverage_complete","orbit_excluded","frequency_count",
                                     "resonance_class_count","periodic_support_count","equilibrium_exists","equilibrium_dimension"})
                    schema->fields.push_back({key,Type::Integer,{}});
                schema->fields.push_back({"equilibrium",Type::SymbolicMatrix,{}});
            }
            if(operation=="classify_radial_orbits") {
                if((count!=3&&count!=4)||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"classify_radial_orbits\",F,X[,options(chart=C,inverse=I)]) with exact columns.");
                for(const auto* key:{"outcome","angular_rate","period_over_pi","radial_polynomial","radius_squared_variable",
                                 "angular_polynomial","least_period_over_pi_formula"})
                    schema->fields.push_back({key,Type::String,{}});
                for(const auto* key:{"coverage_complete","orbit_excluded","orbit_count","continuum","least_period_verified","state_count",
                                     "chart_verified","transverse_hyperbolicity_verified","stationary_continuum",
                                 "orbit_embedding_materialized"})
                    schema->fields.push_back({key,Type::Integer,{}});
                for(const auto* key:{"radius_squared_intervals","stationary_radius_squared_intervals",
                                     "period_over_pi_intervals","orbit_embedding"})
                    schema->fields.push_back({key,Type::SymbolicMatrix,{}});
            }
            if(operation=="scan_spatial_orbits") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"scan_spatial_orbits\",F,X,options(lower=...,upper=...,period=...)) or use options(seed=...,horizon=...).");
                for(const auto* key:{"outcome","method","proof_report","pilot_status"})
                    schema->fields.push_back({key,Type::String,{}});
                for(const auto* key:{"coverage_complete","orbit_excluded","sections_generated","sections_complete",
                                 "region_boxes_examined","unresolved_region_boxes","steps_attempted","root_count",
                                 "least_period_verified_count","contained_returns","outside_returns","unresolved_containment",
                                 "same_orbit_pairs","distinct_orbit_pairs","unresolved_identity_pairs","probes_attempted",
                                 "probes_certified","lyapunov_exclusion_proved","state_count","automatic_region_proposed",
                                 "return_map_verified_count"})
                    schema->fields.push_back({key,Type::Integer,{}});
            }
            if(operation=="search_spatial_orbits") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"search_spatial_orbits\",F,X,options(section=...,lower=...,upper=...)).");
                for(const auto* field:{"outcome","method","proof_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"coverage_complete","root_count","excluded_boxes","unresolved_boxes",
                                       "boxes_examined","steps_attempted","least_period_verified_count",
                                       "state_count","working_precision_bits","return_map_verified_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="discover_spatial_orbit") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"discover_spatial_orbit\",F,X,options(section=...,lower=...,upper=...)).");
                for(const auto* field:{"outcome","method","proof_report","return_map_status"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_exists","unique_in_shooting_box","section_transverse","steps_attempted",
                                       "working_precision_bits","has_binary64_period","state_count","segments","least_period_verified","return_map_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"period_lower","period_upper"})
                    schema->fields.push_back({field,Type::Real,{}});
            }
            if(operation=="discover_periodic_orbit") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"discover_periodic_orbit\",F,[x;y],options(inner_radius=...,outer_radius=...)).");
                for(const auto* field:{"outcome","method","direction","stability","proof_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_exists","unique_on_section","steps_attempted","refinements_accepted",
                                       "working_precision_bits","has_binary64_period","has_binary64_radius"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"period_lower","period_upper","radius_lower","radius_upper"})
                    schema->fields.push_back({field,Type::Real,{}});
            }
            if(operation=="certify_periodic_orbit") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_periodic_orbit\",F,[x;y],options(inner_radius=...,outer_radius=...)).");
                for(const auto* field:{"outcome","method","direction","time_direction","stability","proof_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_exists","unique_in_annulus","visited_cells","working_precision_bits","has_binary64_period"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"period_lower","period_upper"})
                    schema->fields.push_back({field,Type::Real,{}});
            }
            if(operation=="exclude_periodic_lyapunov") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"exclude_periodic_lyapunov\",F,X,options(observable=V)).");
                for(const auto* field:{"outcome","proof_report","entry_order"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_excluded","sign_certificate_verified",
                                       "zero_set_stationarity_verified","prolongation_rounds"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="exclude_periodic_orbits") {
                if(count!=4||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly with a field, states and whole-box orbit exclusion options.");
                for(const auto* field:{"outcome","proof_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"orbit_excluded","sign","boxes_attempted","classified_boxes","unresolved_boxes"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_trapping_region") {
                if(count!=4||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_trapping_region\",F,X,options(lower=...,upper=...)).");
                for(const auto* field:{"outcome","method","domain_status","face_report"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","state_count","visited_cells","certified_faces","outward_faces"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_nonlinear_flow") {
                if(count!=4||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_nonlinear_flow\",F,X,options(initial=...,time=...)).");
                for(const auto* field:{"outcome","method","termination","target_time","certified_time"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","state_count","steps_attempted","certified_steps","variational_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"variation",Type::SymbolicMatrix,{}});
            }
            if(operation=="certify_exponential_integral") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_exponential_integral\",f,x,options(lower=...,rate=...)).");
                for(const auto* field:{"outcome","method","exponential_rate","tail_bound","tail_cutoff","exponential_tail_data"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"tail_target_met","tail_doublings"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_weighted_improper_integral") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_weighted_improper_integral\",f,x,options(lower=...)).");
                for(const auto* field:{"outcome","method","weighted_endpoint_data"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="certify_integral"||operation=="certify_improper_integral") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,operation=="certify_integral"?
                        "Use sympoly(\"certify_integral\",f,x,options(lower=...,upper=...)).":
                        "Use sympoly(\"certify_improper_integral\",f,x,options(lower=...)).");
                for(const auto* field:{"outcome","method"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","panels_requested","panels_certified","midpoint_panels"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_root") {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"certify_root\",f,x,options(lower=...,upper=...)).");
                for(const auto* field:{"outcome","proof","method","derivative_sign"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"root_count","minimum_roots","working_precision_bits","refinements"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="complex_spectrum") {
                if((count!=2&&count!=3)||b!=Type::SymbolicMatrix||(count==3&&arg(2)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"complex_spectrum\", A[,options(imaginary=B,bits=...,max_bits=...,vectors=1)]).");
                for(const auto* field:{"outcome","method","eigenvector_status"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","matrix_order","cluster_count","precision_escalated","has_eigenvectors"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"left_eigenvectors","right_eigenvectors"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="complex_matrix_function") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"complex_matrix_function\", A, options(function=...[,imaginary=B][,bits=...])).");
                for(const auto* field:{"function","outcome","method"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matrix_order","working_precision_bits"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="certify_linear_flow") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"certify_linear_flow\", A, options(initial=X,time=t)).");
                for(const auto* field:{"outcome","method"})schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","state_count"})schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="irregular_auto_connection") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"irregular_auto_connection\", blocks,options(rays=R)).");
                for(const auto* field:{"outcome","normal_form_outcome","method","tail_certificates"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matrix_order","block_count","min_power","working_precision_bits",
                                       "common_pullback_degree","transport_steps","longest_coupling_chain"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"gauge_real","gauge_imaginary","normal_form_real","normal_form_imaginary"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="irregular_polynomial_connection") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"irregular_polynomial_connection\", modes,coupling,options(split=n,rays=R)) or set strict_upper=1 in place of split.");
                for(const auto* field:{"outcome","method","tail_certificates"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matrix_order","working_precision_bits","common_pullback_degree",
                                       "strict_upper","transport_steps","longest_coupling_chain"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="irregular_stokes_connection") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"irregular_stokes_connection\", modes,coupling,options(split=n,direction=ray)).");
                for(const auto* field:{"outcome","method","borel_poles","pulled_back_ray"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"pole_rank","matrix_order","orientation","active_entries","working_precision_bits"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"jump_real","jump_imaginary"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="irregular_riccati_connection") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"irregular_riccati_connection\", coefficients,options(rays=R)).");
                for(const auto* field:{"outcome","method","normalization_method"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matrix_order","normalization_verified","basis_swapped","graph_degree","working_precision_bits","vector_degree"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"gauge_coordinates","gauge_basis"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="coupled_stokes_connection") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"coupled_stokes_connection\",modes,coupling,options(direction=ray)).");
                for(const auto* field:{"outcome","method","borel_certificate","pulled_back_ray"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"pole_rank","matrix_order","orientation","working_precision_bits"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="special_function_enclosure") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"special_function_enclosure\", box, options(function=...)).");
                for(const auto* field:{"outcome","branch","method","function"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"working_precision_bits","derivative_order","derivative_parameter","regularized","asymptotic_terms"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"derivative_multi_index",Type::String,{}});
            }
            if(operation=="fuchsian_matrix_transport"||operation=="fuchsian_singular_connection") {
                const bool singular=operation=="fuchsian_singular_connection";
                if((singular?count!=5:(count!=4&&count!=5))||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||
                   arg(3)!=Type::SymbolicMatrix||(count==5&&arg(4)!=Type::Record))
                    return typed(Type::Record,false,singular?
                        "Use symadvanced(\"fuchsian_singular_connection\", path, poles, residue_blocks, options(...)).":
                        "Use symadvanced(\"fuchsian_matrix_transport\", path, poles, residue_blocks[, options(...)]).");
                for(const auto* field:{"outcome","path_kind","method"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matrix_order","pole_count","edge_count","working_precision_bits",
                                       "requested_tail_bits","step_count","taylor_order","bad_edge","bad_pole"})
                    schema->fields.push_back({field,Type::Integer,{}});
                if(singular)for(const auto* field:{"left_index","right_index","left_cut_side","right_cut_side",
                                                   "left_series_order","right_series_order","left_commuting_resonance","right_commuting_resonance",
                                                   "left_logarithmic_normal_form","right_logarithmic_normal_form",
                                                   "left_jordan_index","right_jordan_index"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="complex_enclosure") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"complex_enclosure\", exact_box, options(function=...)).");
                for(const auto* field:{"outcome","branch","method"})schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"working_precision_bits",Type::Integer,{}});
            }
            if(operation=="rational_canonical") {
                if(count!=2 || (b!=Type::SymbolicMatrix&&b!=Type::RealMatrix&&b!=Type::Symbolic&&b!=Type::Integer))
                    return typed(Type::Record,false,"Use symadvanced(\"rational_canonical\", exact_rational_matrix).");
                for(const auto* field:symbolic::rationalCanonicalMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"block_count",Type::Integer,{}});
                schema->fields.push_back({"coefficient_domain",Type::String,{}});
            }
            if(operation=="smith_form") {
                if(count!=2 || (b!=Type::SymbolicMatrix&&b!=Type::RealMatrix&&b!=Type::Symbolic&&b!=Type::Integer))
                    return typed(Type::Record,false,"Use symadvanced(\"smith_form\", exact_integer_matrix).");
                for(const auto* field:symbolic::smithFormMatrices)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"rank","left_transform_determinant","right_transform_determinant"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"coefficient_domain",Type::String,{}});
            }
            if(operation=="hermite_form") {
                if(count!=2 || (b!=Type::SymbolicMatrix&&b!=Type::RealMatrix&&b!=Type::Symbolic&&b!=Type::Integer))
                    return typed(Type::Record,false,"Use symadvanced(\"hermite_form\", exact_integer_matrix).");
                schema->fields.push_back({"transform",Type::SymbolicMatrix,{}});
                schema->fields.push_back({"rank",Type::Integer,{}});
                schema->fields.push_back({"transform_determinant",Type::Integer,{}});
                schema->fields.push_back({"coefficient_domain",Type::String,{}});
            }
            if(operation=="modular_groebner"||operation=="modular_normal_form"||symbolic::modularIdealProjection(operation)) {
                if(count!=4||arg(3)!=Type::Record||
                   (operation=="modular_normal_form"&&b!=Type::Symbolic&&!scalarType(b)))
                    return typed(Type::Record,false,"Use sympoly(operation, polynomials, variables, options(prime=p,...)).");
                for(const auto* field:{"prime","is_reduced_basis","member"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"coefficient_domain","order"})
                    schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"certificate",Type::SymbolicMatrix,{}});
                if(operation=="modular_eliminate")schema->fields.push_back({"eliminated_count",Type::Integer,{}});
                if(operation=="modular_saturate") {
                    schema->fields.push_back({"saturation_exponents",Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"saturation_factor",Type::Symbolic,{}});
                }
            }
            if(operation=="modular_primary_decompose") {
                if(count!=4||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(modular_primary_decompose,F,X,options(prime=p)).");
                for(const auto* field:{"prime","complete","component_count","quotient_dimension","radical_dimension",
                                       "frobenius_iterations","krull_dimension","fibre_dimension","fibre_radical_dimension"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","coefficient_domain","decomposition_method"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"radical_components","projectors","component_dimensions","component_lengths","residue_degrees"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="modular_matrix") {
                if(count!=3 || arg(2)!=Type::Record ||
                   (b!=Type::SymbolicMatrix&&b!=Type::RealMatrix&&b!=Type::Symbolic&&b!=Type::Integer))
                    return typed(Type::Record,false,"Use symadvanced(\"modular_matrix\", exact_integer_matrix,options(prime=p)).");
                for(const auto* field:symbolic::modularMatrixFields)
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"prime","rank","nullity"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"coefficient_domain",Type::String,{}});
            }
            if(operation=="common_linear_lyapunov") {
                if((count!=2&&count!=3)||(count==3&&arg(2)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"common_linear_lyapunov\",vertices[,options(metric=P,rate=a)]).");
                for(const auto* field:{"vertices","tested_candidates","verified_vertices","failure_vertex"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","requested_rate"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="linear_state_space") {
                if((count!=4&&count!=5)||(count==5&&arg(4)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"linear_state_space\",A,B,C[,options(feedthrough=D,frequency=w)]).");
                for(const auto* field:{"stability","gramian_status","frequency_status","angular_frequency"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"state_count","input_count","output_count","controllability_rank","observability_rank","minimal"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"state_matrix","input_matrix","output_matrix","feedthrough","observability_matrix",
                                       "controllability_gramian","observability_gramian","stability_metric",
                                       "frequency_real","frequency_imaginary"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="verify_affine_sdp") {
                if(count!=4||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"verify_affine_sdp\",stack,c,options(primal=x,dual=Z)).");
                for(const auto* field:{"outcome","primal_status","dual_status","primal_negative_minor","dual_negative_minor"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"variable_count","matrix_order","primal_feasible","dual_feasible",
                                       "primal_minors_checked","dual_minors_checked","complementary"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"upper_bound","lower_bound","duality_gap"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"primal_slack","dual_matrix","dual_residual","complementarity_product"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="strict_convex_qp") {
                if((count!=3&&count!=4)||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"strict_convex_qp\",Q,c[,options(inequalities=G,bounds=h)]).");
                for(const auto* field:{"outcome","working_set","tight_indices"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"tested_candidates","variable_count","inequality_count","kkt_verified",
                                       "search_complete","hessian_positive_definite"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"multipliers","slacks","stationarity_residual"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"objective",Type::Symbolic,{}});
            }
            if(operation=="sylvester"||operation=="verify_continuous_riccati") {
                const bool riccati=operation=="verify_continuous_riccati";
                if(count!=4||(riccati&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,riccati?
                        "Use symadvanced(\"verify_continuous_riccati\",A,B,options(weight=Q,control_weight=R,candidate=P)).":
                        "Use symadvanced(\"sylvester\",A,B,C).");
                if(riccati) {
                    for(const auto* key:{"outcome","stability"})
                        schema->fields.push_back({key,Type::String,{}});
                    for(const auto* key:{"gain","closed_loop","lyapunov"})
                        schema->fields.push_back({key,Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"solution_verified",Type::Integer,{}});
                } else {
                    for(const auto* key:{"operator_rank","free_count"})
                        schema->fields.push_back({key,Type::Integer,{}});
                    for(const auto* key:{"directions","inconsistency_witness"})
                        schema->fields.push_back({key,Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"solution_kind",Type::String,{}});
                    schema->fields.push_back({"witness_pairing",Type::Symbolic,{}});
                }
            }
            if(operation=="linear_lyapunov") {
                if((count!=2&&count!=3)||(count==3&&arg(2)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"linear_lyapunov\",A[,options(weight=Q)]).");
                schema->fields.push_back({"operator_rank",Type::Integer,{}});
                schema->fields.push_back({"outcome",Type::String,{}});
                schema->fields.push_back({"solution_kind",Type::String,{}});
            }
            if(operation=="verify_regional_lyapunov"||operation=="search_diagonal_lyapunov") {
                if(count!=4||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\""+operation+"\",F,X,options(...)).");
                if(operation=="search_diagonal_lyapunov") {
                    for(const auto* field:{"selected_candidate","candidates_tested","candidates_total"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    for(const auto* field:{"search_log","certificate_options"})
                        schema->fields.push_back({field,Type::String,{}});
                }
                for(const auto* field:{"outcome","entry_order"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"equilibrium_verified","normalization_verified","positive_identity_verified",
                                       "decrease_identity_verified","level_inside_box"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"boundary_lower_bound",Type::Symbolic,{}});
            }
            if(operation=="ito_transform") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"ito_transform\",drift,states,options(diffusion=B,map=Phi)).");
                for(const auto* field:{"drift","diffusion","covariance","source_covariance","jacobian","ito_correction"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"interpretation","coefficient_coordinates"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"source_state_count","target_state_count","noise_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="nondimensional_ode") {
                for(const auto* field:{"state_scales","initial_state","observations","boundary_residuals","boundary_times"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"boundary_evidence",Type::String,{}});
                schema->fields.push_back({"time_scale",Type::Symbolic,{}});
                schema->fields.push_back({"transform",Type::String,{}});
                schema->fields.push_back({"initial_domain_status",Type::String,{}});
            }
            if(operation=="zero_dimensional_radical") {
                if((count!=3&&count!=4)||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"zero_dimensional_radical\", F, X[,options(sign=H)]).");
                schema->fields.push_back({"outcome",Type::String,{}});
                for(const auto* field:{"quotient_dimension","radical_dimension","distinct_complex_points",
                                       "distinct_real_points","distinct_nonreal_points","has_point_counts",
                                       "is_radical","has_sign_counts","positive_points","negative_points","zero_points"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"quotient_basis","nilpotent_generators","trace_form","trace_congruence","trace_diagonal"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="shape_primary_decomposition") {
                if(count!=3||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use sympoly(\"shape_primary_decomposition\", F, [x;...;t]) with t last.");
                for(const auto* field:{"outcome","shape_outcome"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"has_components","component_count","nilpotent_component_count","quotient_dimension"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"parameter_components","radical_components","coordinate_relations",
                                       "multiplicities","component_dimensions"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="shape_position") {
                if(count!=3||arg(2)!=Type::SymbolicMatrix)
                    return typed(Type::Record,false,"Use sympoly(\"shape_position\", F, [x;...;t]) with t last.");
                for(const auto* field:{"outcome","dimension_status","parameter_coordinate"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"quotient_dimension","distinct_complex_points","distinct_real_points",
                                       "distinct_nonreal_points","has_point_counts","is_radical"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"parameter_polynomial","squarefree_polynomial"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                schema->fields.push_back({"coordinate_polynomials",Type::SymbolicMatrix,{}});
            }
            if(operation=="regular_chains") {
                if(count!=3||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,"Use sympoly(\"regular_chains\",F,X) with generators and an ordered coordinate vector.");
                for(const auto* field:{"complete","chain_count","unresolved_count","split_attempts"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"initials","saturated_ideals","unresolved_ideals"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"outcome",Type::String,{}});
            }
            if(operation=="ideal_decompose") {
                if((count!=3&&count!=4)||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"ideal_decompose\",F,X[,options(max_trials=...,generic_first=...,max_fibre_dimension=...,max_projections=...,parameter_maps=...,map_parameters=...)]).");
                for(const auto* field:{"outcome","decomposition_method","generic_certificate"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"complete","component_count","quotient_dimension","radical_dimension","trials",
                                       "generic_dimension","generic_radical_dimension"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"primitive_element","primitive_relation"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"radical_components","projectors","component_dimensions",
                                       "component_lengths","residue_degrees","factor_exponents"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="principal_primary") {
                if(count!=3||(b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::BigInteger&&b!=Type::Rational)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,"Use sympoly(\"principal_primary\", F, X) with one exact polynomial generator.");
                schema->fields.push_back({"outcome",Type::String,{}});
                schema->fields.push_back({"multiplicities",Type::SymbolicMatrix,{}});
                for(const auto* field:{"monic_generator","radical_generator","generator_scale"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"component_count","is_radical"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="primary_univariate") {
                if(count!=3||arg(2)!=Type::Symbolic)
                    return typed(Type::Record,false,"Use sympoly(\"primary_univariate\", F, x) for a rational univariate ideal.");
                schema->fields.push_back({"outcome",Type::String,{}});
                for(const auto* field:{"monic_generator","radical_generator"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"bezout","multiplicities"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="ode_taylor") {
                if(count!=4||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"ode_taylor\",F,X,options(initial=...,degree=...)).");
                for(const auto* field:{"outcome","coefficient_order","compatibility"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"degree","verified_orders","first_failure_order","first_failed_constraint"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"constraint_residuals",Type::SymbolicMatrix,{}});
            }
            if(symbolic::trajectoryOperation(operation)) {
                if(count!=4||b!=Type::SymbolicMatrix||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(operation,[F;H],X,options(...)) for trajectory analysis.");
                for(const auto* field:symbolic::trajectoryCounts)
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:symbolic::trajectoryDescriptions)
                    schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"closure",Type::Integer,{}});
                schema->fields.push_back({"input_regularity_guard",Type::Symbolic,{}});
                schema->fields.push_back({"input_derivative_graph",Type::SymbolicMatrix,{}});
            }
            if(operation=="differential_identifiability") {
                if((count!=3&&count!=4)||b!=Type::SymbolicMatrix||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"differential_identifiability\",[F;H],X[,options(...) ]).");
                for(const auto* field:symbolic::differentialIdentifiabilityCounts)
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:symbolic::differentialIdentifiabilityDescriptions)
                    schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"closure",Type::Integer,{}});
            }
            if(operation=="variational_jets") {
                if((count!=3&&count!=4)||b!=Type::Symbolic||arg(2)!=Type::SymbolicMatrix||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"variational_jets\",L,J[,options(time=t,parameters=P)]).");
                for(const auto* field:{"energy","explicit_time_derivative","energy_identity_residual","noether_charge","noether_defect",
                               "constraint_determinant","constraint_reaction_power_numerator",
                               "constraint_time_power_numerator","constrained_energy_rate_numerator",
                               "constraint_work_identity_residual","constraint_energy_balance_residual","constraint_determinant_at_anchor",
                               "lagrangian_denominator"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"momenta","highest_derivative_hessian",
                               "constraint_values","constraint_tangent","constraint_acceleration",
                               "constraint_jacobian","constraint_kkt_matrix","constraint_kkt_right",
                               "constraint_acceleration_numerators","constraint_multiplier_numerators","constraint_reaction_numerators",
                               "constraint_prolongations","constraint_highest_jet_numerators","constraint_anchor_residuals",
                               "constraint_anchor_highest_jets","constraint_anchor_multipliers","denominator_guards"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"noether_status",Type::String,{}});
                schema->fields.push_back({"constraint_status",Type::String,{}});
                schema->fields.push_back({"constraint_anchor_status",Type::String,{}});
                for(const auto* field:{"derivative_order","coordinate_count","time_translation_invariant","noether_verified",
                               "constraint_count","constraint_verified","noether_constraint_tangency_verified",
                               "constraint_highest_order","constraint_anchor_verified","rational_action"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="ideal_syzygies") {
                if(count!=3||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,"Use sympoly(\"ideal_syzygies\",F,X).");
                for(const auto* field:{"generator_count","critical_pairs_verified","groebner_basis_size"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="reconstruct_recurrence"||operation=="operator_series_recurrence") {
                const bool fit=operation=="reconstruct_recurrence";
                if(b!=Type::SymbolicMatrix||(fit?(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record):
                                                              (count!=3||arg(2)!=Type::SymbolicMatrix)))
                    return typed(Type::Record,false,fit?
                        "Use sympoly(\"reconstruct_recurrence\",coefficients,n,options(...)).":
                        "Use sympoly(\"operator_series_recurrence\",A,[x;n]).");
                schema->fields.push_back({"outcome",Type::String,{}});
                for(const auto* key:{"recurrence_order","coefficient_degree"})
                    schema->fields.push_back({key,Type::Integer,{}});
                if(fit) {
                    for(const auto* key:{"training_equations","holdout_equations_checked","first_failed_index"})
                        schema->fields.push_back({key,Type::Integer,{}});
                    schema->fields.push_back({"holdout_residual",Type::String,{}});
                } else {
                    schema->fields.push_back({"equation_offset",Type::Integer,{}});
                    schema->fields.push_back({"initial_constraints",Type::SymbolicMatrix,{}});
                }
            }
            if(operation=="ramified_series") {
                if(count!=4||b!=Type::Symbolic||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"ramified_series\",P,[x;y],options(leading=c)).");
                for(const auto* field:{"outcome","at"})schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"matching_branches","valuation","ramification","residual_order","branch_count",
                                       "selected_branch","unresolved_count","exact_branch","field_degree"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"branches",Type::String,{}});
                schema->fields.push_back({"field_polynomial",Type::Symbolic,{}});
                schema->fields.push_back({"field_isolator",Type::SymbolicMatrix,{}});
            }
            if(operation=="operator_factor") {
                if((count!=3&&count!=4)||(b!=Type::SymbolicMatrix&&b!=Type::Symbolic)||arg(2)!=Type::Symbolic||
                   (count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"operator_factor\",A,x[,options(right=B)]).");
                schema->fields.push_back({"outcome",Type::String,{}});
                for(const auto* field:{"left_order","right_order","result_order"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"right_factor","remainder"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                schema->fields.push_back({"solution_witness",Type::Symbolic,{}});
                schema->fields.push_back({"wronskian_witness",Type::Symbolic,{}});
                schema->fields.push_back({"exterior_vector",Type::SymbolicMatrix,{}});
                for(const auto* field:{"exterior_dimension","exterior_kernel_dimension","exterior_search_complete",
                                       "rank_one_search_complete","rank_one_families_tested","rank_one_residue_tuples"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"exterior_attempts","verification_method","gauge_mode","fuchsian_data"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"fuchsian_gauge","polynomial_witness","logarithmic_derivative","exterior_logarithmic_gauge"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
            }
            if(operation=="operator_adjoint") {
                if(count!=3||b!=Type::SymbolicMatrix||arg(2)!=Type::Symbolic)
                    return typed(Type::Record,false,"Use sympoly(\"operator_adjoint\",A,x).");
                for(const auto* field:{"left_order","result_order","self_adjoint"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"coefficient_order","verification_method"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="operator_transform") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::Symbolic||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"operator_transform\",A,x,options(operation=...)).");
                for(const auto* field:{"left_order","result_order","state_dimension"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"transform","coefficient_order","verification_method"})
                    schema->fields.push_back({field,Type::String,{}});
            }
            if(n=="sympoly"&&symbolic::differentialOperatorOperation(operation)) {
                if(count!=4||arg(2)!=Type::Symbolic||arg(3)!=Type::Record||
                   (b!=Type::Symbolic&&b!=Type::SymbolicMatrix&&b!=Type::Integer&&
                    b!=Type::BigInteger&&b!=Type::Rational&&b!=Type::RealMatrix))
                    return typed(Type::Record,false,
                        "Use sympoly(\"operator_compose\",A,x,options(right=B)) or sympoly(\"operator_apply\",A,x,options(argument=f)).");
                schema->fields.push_back({"left_order",Type::Integer,{}});
                schema->fields.push_back({"verification_method",Type::String,{}});
                if(operation=="operator_closure") {
                    schema->fields.push_back({"state_dimension",Type::Integer,{}});
                    schema->fields.push_back({"closure",Type::String,{}});
                    for(const auto* field:{"left_multiplier","right_multiplier","left_bezout","right_bezout"})
                        schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                }
                if(operation!="operator_apply") {
                    schema->fields.push_back({"right_order",Type::Integer,{}});
                    schema->fields.push_back({"result_order",Type::Integer,{}});
                    schema->fields.push_back({"coefficient_order",Type::String,{}});
                }
            }
            if(n=="sympoly"&&operation=="dae_analytic_lift") {
                if(count!=4||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"dae_analytic_lift\",R,J,options(initial_jet=J0)) or provide an exact chart.");
                for(const auto* field:{"outcome","chart_method","chart_certificate"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"source_jet_rank","source_jet_singular","unique_in_chart","jet_order",
                                       "independent_coordinates","algebraic_coordinates","free_chart_rate_count",
                                       "regularized_branch_count","stationary_alternative_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"chart_determinant","determinant_at_anchor"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"initial_jet","chart_rates"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(n=="sympoly"&&symbolic::differentialJetRingOperation(operation)) {
                const bool normal=operation=="differential_normal_form";
                if((normal&&count!=4)||(count==4&&arg(3)!=Type::Record)||
                   (b!=Type::Symbolic&&b!=Type::SymbolicMatrix&&b!=Type::Integer&&
                    b!=Type::BigInteger&&b!=Type::Rational&&b!=Type::RealMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,
                        "Use sympoly(operation, equations, jets_or_states[,options(...)]) with exact polynomials.");
                schema->fields.push_back({"verification_scope",Type::String,{}});
                if(operation=="discover_invariant_branches") {
                    for(const auto* field:{"component_count","candidate_count","factored_seed_count"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"components",Type::String,{}});
                    schema->fields.push_back({"cofactors",Type::SymbolicMatrix,{}});
                } else {
                    for(const auto* field:{"jet_order","prolonged_count"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"prolonged_generators",Type::SymbolicMatrix,{}});
                    if(normal) {
                        schema->fields.push_back({"ranking",Type::String,{}});
                        for(const auto* field:{"basis","basis_certificates","query_certificates"})
                            schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                    } else {
                        for(const auto* field:{"keep_order","component_count","excluded_component_count",
                                               "unsaturated_count","persistent_rank"})
                            schema->fields.push_back({field,Type::Integer,{}});
                        for(const auto* field:{"components","excluded_components","projection_scope"})
                            schema->fields.push_back({field,Type::String,{}});
                        schema->fields.push_back({"projection_certificates",Type::SymbolicMatrix,{}});
                    }
                }
            }
            if(operation=="differential_characteristic_decompose") {
                if((count!=3&&count!=4)||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix&&b!=Type::Integer)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||(count==4&&arg(3)!=Type::Record))
                    return typed(Type::Record,false,"Use sympoly(\"differential_characteristic_decompose\",P,J[,options(...)]) with consecutive jet symbols in a column for one state or one row per state.");
                for(const auto* key:{"complete","component_count","singular_split_count","discarded_count","unresolved_count",
                                     "free_rate_component_count","hidden_constraint_rounds"})
                    schema->fields.push_back({key,Type::Integer,{}});
                for(const auto* key:{"outcome","components","splits","unresolved"})
                    schema->fields.push_back({key,Type::String,{}});
            }
            if(operation=="differential_decompose") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix&&b!=Type::Integer)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"differential_decompose\",F,X,options(constraint=C)).");
                schema->fields.push_back({"time_symbol",Type::String,{}});
                for(const auto* field:{"component_count","discarded_count","unresolved_count","complete",
                                       "constraint_count","seed_reduction_count","control_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"seed_reductions",Type::String,{}});
                for(const auto* field:{"outcome","components"})schema->fields.push_back({field,Type::String,{}});
                schema->fields.push_back({"domain_factor",Type::Symbolic,{}});
            }
            if(operation=="dae_decompose") {
                if(count!=4||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"dae_decompose\",F,X,options(velocities=V)).");
                for(const auto* field:{"outcome","singular_status","time_symbol","components","jet_graph_kind"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"complete","regular_complete","component_count","singular_acceleration_checked",
                                       "jet_graph_verified","prolongation_rounds","free_velocity_count",
                                       "regular_component_count","singular_component_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"velocity_jacobian_determinant","regular_domain_factor","jet_guard"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                schema->fields.push_back({"acceleration_numerators",Type::SymbolicMatrix,{}});
            }
            if(operation=="differential_jet_fiber") {
                if(count!=4||(arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"differential_jet_fiber\",[F;H],X,options(measured=Y[,parameters=P])).");
                for(const auto* field:{"outcome","domain_conditions"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"quotient_dimension","distinct_real_points","distinct_complex_points","has_point_counts"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"jet_formulas",Type::SymbolicMatrix,{}});
                schema->fields.push_back({"localization_guard",Type::Symbolic,{}});
            }
            if(operation=="verify_lie_symmetry") {
                if(count!=4||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"verify_lie_symmetry\",F,X,options(time=t,generator=Xi)).");
                for(const auto* field:{"outcome","domain_conditions","time_symbol"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"symmetry_verified","nontrivial_generator","nonzero_characteristic"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"characteristic",Type::SymbolicMatrix,{}});
            }
            if(operation=="discover_rational_integrals"||operation=="restrict_polynomial_flow") {
                if((count!=3&&count!=4)||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||
                   (count==4&&arg(3)!=Type::Record)||(operation=="restrict_polynomial_flow"&&count!=4))
                    return typed(Type::Record,false,"Supply exact fields and declared coordinates as columns and the operation options.");
                schema->fields.push_back({"outcome",Type::String,{}});
                if(operation=="discover_rational_integrals") {
                    schema->fields.push_back({"factor_count",Type::Integer,{}});
                } else {
                    for(const auto* key:{"inverse_verified","invariance_verified"})
                        schema->fields.push_back({key,Type::Integer,{}});
                    schema->fields.push_back({"tangency",Type::SymbolicMatrix,{}});
                }
            }
            if(operation=="search_time_symmetries"||operation=="integrability_test"||operation=="reduce_integral_level") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(2)!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply the exact field and coordinates as columns and a typed options record.");
                if(operation=="search_time_symmetries") {
                    for(const auto* field:{"basis_dimension","degree","determining_rank"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"denominator",Type::Symbolic,{}});
                } else if(operation=="integrability_test") {
                    for(const auto* field:{"basis_dimension","degree","generic_functional_rank","full_local_reduction"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"nonzero_rank_minor",Type::Symbolic,{}});
                } else {
                    schema->fields.push_back({"outcome",Type::String,{}});
                    schema->fields.push_back({"coordinate",Type::Integer,{}});
                    for(const auto* field:{"level_graph","tangency_residual"})
                        schema->fields.push_back({field,Type::Symbolic,{}});
                }
            }
            if(operation=="restrict_affine_flow") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"restrict_affine_flow\",F,X,options(coordinates=U,embedding=B,offset=b,projection=C)).");
                for(const auto* field:{"outcome","parameter_conditions"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"ambient_dimension","reduced_dimension","chart_rank","inverse_verified","invariance_verified"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"embedding_map","coordinate_map","invariance_residual"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            }
            if(operation=="differential_eliminate") {
                if(count!=4||b!=Type::SymbolicMatrix||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Use sympoly(\"differential_eliminate\",[F;H],X,options(jets=J)).");
                for(const auto* field:{"outcome","domain_conditions","branch_status","branch_conditions",
                                       "time_symbol","checked_relations"})
                    schema->fields.push_back({field,Type::String,{}});
                for(const auto* field:{"derivative_order","relation_count","branch_constraint_count",
                                       "verified_relation_count","nonzero_residual_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            if(operation=="observable_ode") {
                for(const auto* field:{"derivative_order","searched_order"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"outcome",Type::String,{}});
            }
            if(operation=="reduce_dimensionless_search") {
                if(count!=3||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix))
                    return typed(Type::Record,false,"Use symadvanced(\"reduce_dimensionless_search\",D,C) with two exact symbolic matrices.");
                for(const auto* field:{"group_exponents","group_values"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"dimension_rank","groups","candidate_count","class_count","discarded_count"})
                    schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"basis_scope",Type::String,{}});
            }
            if(operation=="certify_rational_dimension_scales"||operation=="shapley_polynomial_density") {
                const bool scales=operation=="certify_rational_dimension_scales";
                if(count!=4||(scales?(b!=Type::SymbolicMatrix&&b!=Type::RealMatrix):(b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::Real))||
                   (arg(2)!=Type::Symbolic&&arg(2)!=Type::SymbolicMatrix)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,"Supply a dimension matrix or polynomial response, declared variables and support options.");
                schema->fields.push_back({"outcome",Type::String,{}});
                if(scales) {
                    for(const auto* field:{"boxes_checked","root_bits"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    for(const auto* field:{"anchor_exponents","anchor_intervals","reciprocal_scales"})
                        schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                    schema->fields.push_back({"scale_certificate",Type::String,{}});
                } else {
                    for(const auto* field:{"density_mass","response_mean","response_variance"})
                        schema->fields.push_back({field,Type::Symbolic,{}});
                    for(const auto* field:{"effects","variance_contributions"})
                        schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                    for(const auto* field:{"has_effects","input_count","subset_count","subsets_evaluated","certified_density_boxes","exact_subset_count"})
                        schema->fields.push_back({field,Type::Integer,{}});
                    schema->fields.push_back({"subset_variances",Type::String,{}});
                    schema->fields.push_back({"coefficient_domain",Type::String,{}});
                }
            }
            if(operation=="shapley_finite"||operation=="shapley_gaussian_polynomial"||operation=="shapley_student_t") {
                const bool finite=operation=="shapley_finite";
                const bool student=operation=="shapley_student_t";
                if(finite) {
                    if(count!=3||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix)||arg(2)!=Type::Record)
                        return typed(Type::Record,false,"Use symadvanced(\"shapley_finite\",X,options(weights=w,response=y)) with exact data.");
                } else if(count!=4||(b!=Type::Symbolic&&b!=Type::Integer&&b!=Type::Real)||
                          (arg(2)!=Type::SymbolicMatrix&&arg(2)!=Type::Symbolic)||arg(3)!=Type::Record)
                    return typed(Type::Record,false,student?
                        "Use sympoly(\"shapley_student_t\",f,X,options(scatter=S,dof=nu[,mean=m])).":
                        "Use sympoly(\"shapley_gaussian_polynomial\",f,X,options(covariance=C[,mean=m])).");
                if(student) {
                    schema->fields.push_back({"degrees_of_freedom",Type::Symbolic,{}});
                    schema->fields.push_back({"explained_variances",Type::SymbolicMatrix,{}});
                }
                for(const auto* field:{"effects","variance_contributions"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"response_mean","response_variance"})
                    schema->fields.push_back({field,Type::Symbolic,{}});
                for(const auto* field:{"has_effects","input_count","subset_count","subsets_evaluated"})
                    schema->fields.push_back({field,Type::Integer,{}});
                if(finite)for(const auto* field:{"support_size","zero_weight_rows"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","coefficient_domain"})schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="dimension_scales") {
                if(count!=3||(b!=Type::Symbolic&&b!=Type::SymbolicMatrix&&b!=Type::RealMatrix&&b!=Type::Integer)||
                   arg(2)!=Type::Record)
                    return typed(Type::Record,false,"Use symadvanced(\"dimension_scales\",D,options(anchors=...,anchor_scales=...)).");
                for(const auto* field:{"anchor_exponents","anchor_columns","reciprocal_scales","latent_exponents"})
                    schema->fields.push_back({field,Type::SymbolicMatrix,{}});
                for(const auto* field:{"dimension_rank","quantities","problem_column","root_degree","root_bits"})
                    schema->fields.push_back({field,Type::Integer,{}});
                for(const auto* field:{"outcome","radicand","anchor_mode"})schema->fields.push_back({field,Type::String,{}});
            }
            if(operation=="dimensionless_groups") {
                if((count!=2&&count!=3)||(count==3&&arg(2)!=Type::Record))
                    return typed(Type::Record,false,"Use symadvanced(\"dimensionless_groups\",D[,options(lattice=1)]).");
                for(const auto* field:symbolic::dimensionlessGroupCounts)schema->fields.push_back({field,Type::Integer,{}});
                schema->fields.push_back({"basis_scope",Type::String,{}});
            }
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(n=="symoriginal")
            return typed(Type::String,count==1&&a==Type::SymbolicElement,"Use symoriginal(symbolic_element).");
        if(n=="symform")
            return typed(Type::SymbolicMatrix,count==4&&a==Type::String&&arg(3)==Type::Record,
                "Use symform(operation, coefficients, variables, options(degree=..., other_degree=..., other=...)).");
        if(n=="symeulerlagrange")
            return typed(Type::SymbolicMatrix,(count==4||count==5)&&a==Type::Symbolic,
                "Use symeulerlagrange(L, coordinates, velocities, accelerations[, time]).");
        if(n=="symfrechet") {
            const bool settings=count==3&&arg(2)==Type::Record;
            const auto optionsSchema=settings?value->children[2]->schema:nullptr;
            const bool grouped=optionsSchema&&std::ranges::any_of(optionsSchema->fields,[](const auto& field) {
                return field.name=="directions";
            });
            const bool tensor=settings&&!grouped;
            if (count) value->schema=value->children.front()->schema;
            if(tensor) {
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=value->schema&&value->schema->symbolicComplex;
                value->schema=std::move(schema);
            }
            return typed(tensor?Type::SymbolicMatrix:a,(count>=3&&count<=18) &&
                (a==Type::Symbolic||a==Type::SymbolicMatrix||a==Type::SymbolicElement) &&
                (b==Type::Symbolic||b==Type::SymbolicMatrix) &&
                (settings||arg(2)!=Type::Record),
                "Use symfrechet(F,X,d1,...,dk), options(directions=D) or options(order=k[,indices=M]).");
        }
        const auto mpTensorDomain=[&](std::size_t index) {
            if(arg(index)!=Type::Tensor||!value->children[index]->schema)return Type::Invalid;
            const auto& schema=*value->children[index]->schema;
            return schema.shape.size()<=2&&precisionScalarType(schema.tensorEntryType)?
                schema.tensorEntryType:Type::Invalid;
        };
        const auto mpComplexMatrix=[&](std::size_t index) {
            if(index>=count)return false;
            const auto& input=value->children[index];
            return input->type==Type::Complex||complexPrecisionType(input->type)||
                complexPrecisionType(mpTensorDomain(index))||
                (input->schema&&input->schema->symbolicComplex);
        };
        const auto mpMatrixArgument=[&](std::size_t index,bool supportsComplex=false) {
            if(index>=count||(!supportsComplex&&mpComplexMatrix(index)))return false;
            const auto kind=arg(index);
            return kind==Type::SymbolicMatrix||kind==Type::RealMatrix||kind==Type::Symbolic||
                kind==Type::Integer||kind==Type::Real||kind==Type::Complex||precisionScalarType(kind)||
                mpTensorDomain(index)!=Type::Invalid;
        };
        const auto mpTensorFields=[&](ValueSchema& schema,Type domain,std::initializer_list<const char*> names) {
            if(arg(0)!=Type::Tensor&&arg(1)!=Type::Tensor)return;
            schema.fields.push_back({"has_tensor_outputs",Type::Integer,{}});
            for(const auto* name:names)
                schema.fields.push_back({std::string(name)+"_tensor",Type::Tensor,tensorSchema(domain,{})});
        };
        if(n=="mpsvd") {
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","estimated_numerical_rank","working_digits","converged","sweeps"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"value","u","v","singular_values"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            for(const auto* field:{"numerical_rank_threshold","quality_threshold","input_norm_inf",
                 "input_residual_inf","relative_residual_inf","u_orthogonality_defect_inf","v_orthogonality_defect_inf",
                 "reciprocal_condition_estimate"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            mpTensorFields(*schema,Type::MpReal,{"u","singular_values","v"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==2&&b==Type::Integer&&
                mpMatrixArgument(0),
                "Use mpsvd(A, decimal_digits) with a closed real matrix.");
        }
        if(n=="mpqr") {
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","estimated_numerical_rank","working_digits"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"value","q","r"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            schema->fields.push_back({"permutation",Type::RealMatrix,{}});
            for(const auto* field:{"numerical_rank_threshold","quality_threshold","input_norm_inf",
                 "input_residual_inf","relative_residual_inf","orthogonality_defect_inf"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            mpTensorFields(*schema,Type::MpReal,{"q","r"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==2&&b==Type::Integer&&
                mpMatrixArgument(0),
                "Use mpqr(A, decimal_digits) with a closed real matrix.");
        }
        if(n=="mpexpm"||n=="mpmatrixfun") {
            const bool entire=n=="mpmatrixfun";
            const bool complex=mpComplexMatrix(0)||(entire&&(mpComplexMatrix(3)||mpComplexMatrix(4)||mpComplexMatrix(5)));
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","working_digits","squarings","taylor_terms","derivative_order"})
                schema->fields.push_back({field,Type::Integer,{}});
            auto matrixSchema=std::make_shared<ValueSchema>();
            matrixSchema->symbolicComplex=complex;
            schema->fields.push_back({"value",Type::SymbolicMatrix,std::move(matrixSchema)});
            schema->fields.push_back({"relative_refinement_defect",Type::Symbolic,{}});
            if(std::ranges::any_of(value->children,[](const auto& input){return input->type==Type::Tensor;})) {
                schema->fields.push_back({"has_tensor_outputs",Type::Integer,{}});
                schema->fields.push_back({"value_tensor",Type::Tensor,
                    tensorSchema(complex?Type::MpComplex:Type::MpReal,{})});
            }
            value->schema=std::move(schema);
            return typed(Type::Record,mpMatrixArgument(0,true)&&
                ((!entire&&count==2&&b==Type::Integer)||
                 (entire&&count>=3&&count<=6&&b==Type::String&&
                    value->children[2]->type==Type::Integer&&(count<4||mpMatrixArgument(3,true))&&
                    (count<5||mpMatrixArgument(4,true))&&(count<6||mpMatrixArgument(5,true)))),
                "Use mpexpm(A,digits) or mpmatrixfun(A,function_name,digits[,E[,F[,G]]]) with real or complex matrices.");
        }
        if(n=="mpeigsym") {
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","working_digits","sweeps"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"value","values","vectors"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            for(const auto* field:{"quality_threshold","input_residual_inf","relative_residual_inf","orthogonality_defect_inf"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            mpTensorFields(*schema,Type::MpReal,{"values","vectors"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==2&&b==Type::Integer&&
                mpMatrixArgument(0),
                "Use mpeigsym(A, decimal_digits) with a closed real symmetric matrix.");
        }
        if(n=="mpsparsecg"||n=="mpsparsegmres"||n=="mpoperatorgmres"||
           n=="mpsparsebicgstab"||n=="mpoperatorbicgstab") {
            const bool gmres=n!="mpsparsecg",matrixFree=n=="mpoperatorgmres"||n=="mpoperatorbicgstab";
            const auto rhsIndex=matrixFree?2u:3u;
            const bool complex=gmres&&(mpComplexMatrix(matrixFree?0u:2u)||mpComplexMatrix(rhsIndex)||
                (matrixFree&&mpComplexMatrix(1u)));
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method","preconditioner"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","converged","iterations","restarts","working_digits",
                 "diagnostic_bit_precision"})
                schema->fields.push_back({field,Type::Integer,{}});
            if(gmres) {
                schema->fields.push_back({"operator_kind",Type::String,{}});
                schema->fields.push_back({"diagnostic_norm",Type::String,{}});
                schema->fields.push_back({"restart_dimension",Type::Integer,{}});
                schema->fields.push_back({"has_tensor_outputs",Type::Integer,{}});
                if(arg(rhsIndex)==Type::Tensor)
                    schema->fields.push_back({"value_tensor",Type::Tensor,tensorSchema(complex?Type::MpComplex:Type::MpReal,{})});
            } else schema->fields.push_back({"nonzeros",Type::Integer,{}});
            for(const auto* field:{"input_residual_inf","relative_residual_inf","residual_threshold"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            auto solution=std::make_shared<ValueSchema>();
            solution->symbolicComplex=complex;
            schema->fields.push_back({"value",Type::SymbolicMatrix,std::move(solution)});
            value->schema=std::move(schema);
            const auto indexVector=[](Type type) {
                return type==Type::Integer||type==Type::IntegerRange||type==Type::RealMatrix;
            };
            if(matrixFree)
                return typed(Type::Record,(count==4||count==5)&&mpMatrixArgument(0,true)&&
                    (arg(1)==Type::Symbolic||arg(1)==Type::SymbolicMatrix)&&mpMatrixArgument(2,true)&&
                    arg(3)==Type::Integer&&(count==4||arg(4)==Type::Record),
                    "Use mpoperatorgmres(F,X,b,decimal_digits[,options(...)]) with a checked homogeneous linear action F in coordinates X.");
            return typed(Type::Record,(count==5||count==6)&&indexVector(arg(0))&&indexVector(arg(1))&&
                mpMatrixArgument(2,gmres)&&mpMatrixArgument(3,gmres)&&arg(4)==Type::Integer&&(count==5||arg(5)==Type::Record),
                "Give sparse row and column indices, a coefficient vector, an RHS, digits and optional settings. CG requires real data.");
        }
        if(n=="mplu") {
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method","rounding"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","factors_valid","estimated_numerical_rank","nonzero_elimination_pivots",
                 "working_digits","bit_precision","diagnostic_bit_precision"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"input_residual_inf","working_residual_inf","relative_residual_inf","input_norm_inf",
                 "numerical_rank_threshold","quality_threshold"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            for(const auto* field:{"value","l","u"})schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            for(const auto* field:{"row_permutation","column_permutation"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            mpTensorFields(*schema,Type::MpReal,{"l","u"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==2&&mpMatrixArgument(0)&&b==Type::Integer,
                "Use mplu(A,decimal_digits) with a closed real square matrix or precision tensor.");
        }
        if(n=="mplstsq") {
            const bool complex=mpComplexMatrix(0)||mpComplexMatrix(1);
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph",
                 "outcome","method","diagnostic_norm"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","estimated_numerical_rank","embedded_real_numerical_rank","working_digits"})
                schema->fields.push_back({field,Type::Integer,{}});
            schema->fields.push_back({"value",Type::SymbolicMatrix,{}});
            schema->fields.push_back({"permutation",Type::RealMatrix,{}});
            for(const auto* field:{"numerical_rank_threshold","quality_threshold","relative_qr_residual_inf",
                 "orthogonality_defect_inf","fit_residual_inf","stationarity_residual_inf","relative_stationarity_inf"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            mpTensorFields(*schema,complex?Type::MpComplex:Type::MpReal,{"value"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==3&&mpMatrixArgument(0,true)&&mpMatrixArgument(1,true)&&arg(2)==Type::Integer,
                "Use mplstsq(A,B,decimal_digits) with real or complex matrices or precision tensors, and rows(A)>=columns(A).");
        }
        if(n=="mplinsolve") {
            const bool complex=mpComplexMatrix(0)||mpComplexMatrix(1);
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"execution","representation","verification","coverage","evidence","diagnostic",
                 "provider","provider_version","operation","text","latex","graph","conditions","data","input_graph","outcome"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"has_value","estimated_numerical_rank","condition_estimate_reliable"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"condition_estimate_inf","reciprocal_condition_estimate_inf",
                 "estimated_relative_backward_error","input_residual_inf","working_residual_inf"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            auto matrixSchema=std::make_shared<ValueSchema>();
            matrixSchema->symbolicComplex=complex;
            schema->fields.push_back({"value",Type::SymbolicMatrix,std::move(matrixSchema)});
            mpTensorFields(*schema,complex?Type::MpComplex:Type::MpReal,{"value"});
            value->schema=std::move(schema);
            return typed(Type::Record,count==3&&mpMatrixArgument(0,true)&&mpMatrixArgument(1,true)&&arg(2)==Type::Integer,
                "Use mplinsolve(A, B, decimal_digits) with closed real or complex matrices or precision tensors.");
        }
        if(n=="mpbvpsolve") {
            const auto coordinates=[](Type type) {
                return type==Type::Symbolic||type==Type::SymbolicMatrix||type==Type::Integer||
                    type==Type::Real||type==Type::RealMatrix||type==Type::Tensor||type==Type::String||
                    (precisionScalarType(type)&&!complexPrecisionType(type));
            };
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"outcome","method","arclength_seed_outcome"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"digits","verified","iterations","flow_evaluations","steps","field_evaluations",
                                   "continuation_completed","arclength_completed"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"t","states","knots","node_states","history","continuation_values",
                                   "continuation_initial","arclength_parameters","arclength_initial"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            for(const auto* field:{"boundary_residual","continuity_residual"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            value->schema=std::move(schema);
            return typed(Type::Record,count==4&&(a==Type::SymbolicModel||a==Type::OdeModel)&&
                coordinates(arg(1))&&coordinates(arg(2))&&arg(3)==Type::Record,
                "Use mpbvpsolve(model, initial, knots, options(boundary=F,left_state=L,right_state=R)).");
        }
        if(n=="mpfdesolve"||n=="mpfderesume") {
            const bool resume=n=="mpfderesume";
            const bool descriptor=a==Type::Record;
            const auto coordinates=[&](std::size_t index) {
                const auto t=arg(index);
                if(t==Type::Tensor) {
                    const auto spec=value->children[index]->schema;
                    return spec&&precisionScalarType(spec->tensorEntryType)&&
                        !complexPrecisionType(spec->tensorEntryType)&&(spec->shape.empty()||spec->shape.size()==1);
                }
                return t==Type::Symbolic||t==Type::SymbolicMatrix||t==Type::SymbolicElement||
                    t==Type::Integer||t==Type::Real||t==Type::RealMatrix||t==Type::Pentarnion||
                    t==Type::Element||t==Type::String||(precisionScalarType(t)&&!complexPrecisionType(t));
            };
            auto schema=std::make_shared<ValueSchema>();
            auto history=std::make_shared<ValueSchema>();
            for(const auto* field:{"format","sha256","payload"})history->fields.push_back({field,Type::String,{}});
            schema->fields.push_back({"checkpoint",Type::Record,std::move(history)});
            for(const auto* field:{"t","values","rhs_values","refinement_maxima","refinement_scaled_maxima"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            schema->fields.push_back({"refinement_grids",Type::RealMatrix,{}});
            for(const auto* field:{"alpha_point","lower_terminal","last_accepted_time","h"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            for(const auto* field:{"format","operator","alpha","requested_method","actual_method","backend","status",
                                   "evidence","interpolation","diagnostic","refinement_status","jacobian_source",
                                   "checkpoint_status","state_names","model_identity"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"digits","bits","dimension","requested_steps","accepted_steps","completed",
                                   "field_evaluations","jacobian_evaluations","nonlinear_iterations","nonlinear_convergences",
                                   "history_work","estimated_history_work","interpolated_samples","retained_cells","checkpoint_bytes","approximate_input"})
                schema->fields.push_back({field,Type::Integer,{}});
            value->schema=std::move(schema);
            const bool model=descriptor||a==Type::SymbolicModel||a==Type::OdeModel;
            const bool okay=resume?count==3&&b==Type::Record&&arg(2)==Type::Record:
                descriptor?count==3&&arg(2)==Type::Record&&coordinates(1):
                           count==4&&arg(3)==Type::Record&&coordinates(1)&&coordinates(2);
            return typed(Type::Record,model&&okay,resume?
                "Use mpfderesume(model, checkpoint, options(additional_steps=...)).":
                "Use mpfdesolve(model, initial, output_times, options(alpha=...)) or mpfdesolve(descriptor, output_times, options(...)).");
        }
        if(n=="mpodesolve"||n=="mpcomplexodesolve") {
            const bool complex=n=="mpcomplexodesolve";
            const auto coordinates=[&](std::size_t index) {
                const auto t=arg(index);
                const bool complexInitial=complex&&index==1;
                if(t==Type::Tensor) {
                    const auto spec=value->children[index]->schema;
                    return spec&&precisionScalarType(spec->tensorEntryType)&&
                        (complexInitial||!complexPrecisionType(spec->tensorEntryType))&&
                        (spec->shape.empty()||spec->shape.size()==1);
                }
                return t==Type::Symbolic||t==Type::SymbolicMatrix||t==Type::SymbolicElement||
                    t==Type::Integer||t==Type::Real||t==Type::RealMatrix||t==Type::Pentarnion||
                    t==Type::Element||t==Type::String||(precisionScalarType(t)&&(complexInitial||!complexPrecisionType(t)))||
                    (complexInitial&&t==Type::Complex);
            };
            const auto options=count==4?value->children[3]->schema:nullptr;
            const bool tensorReport=b==Type::Tensor||arg(2)==Type::Tensor||
                (options&&std::any_of(options->fields.begin(),options->fields.end(),[](const auto& field) {
                    return field.name=="tensor_outputs";
                }));
            auto schema=std::make_shared<ValueSchema>();
            auto stateSchema=std::make_shared<ValueSchema>();
            stateSchema->symbolicComplex=complex;
            for(const auto* field:{"t","tangent","growth_rates","sensitivity"})
                schema->fields.push_back({field,Type::SymbolicMatrix,{}});
            schema->fields.push_back({"values",Type::SymbolicMatrix,std::move(stateSchema)});
            if(complex)schema->fields.push_back({"tangent_dimension",Type::Integer,{}});
            if(tensorReport) {
                for(const auto* field:{"t_tensor","tangent_tensor","growth_rates_tensor","sensitivity_tensor"})
                    schema->fields.push_back({field,Type::Tensor,tensorSchema(Type::MpReal,{})});
                schema->fields.push_back({"values_tensor",Type::Tensor,tensorSchema(complex?Type::MpComplex:Type::MpReal,{})});
                for(const auto* field:{"has_tensor_values","has_tensor_tangent","has_tensor_growth_rates","has_tensor_sensitivity"})
                    schema->fields.push_back({field,Type::Integer,{}});
            }
            for(const auto* field:{"execution","coverage","evidence","outcome","diagnostic","method","abi","data",
                                   "mass_matrix_kind","sensitivity_parameters"})
                schema->fields.push_back({field,Type::String,{}});
            for(const auto* field:{"digits","accepted_steps","rejected_steps","field_evaluations","has_error_estimate",
                                   "mass_real_coordinate_rank","sensitivity_count"})
                schema->fields.push_back({field,Type::Integer,{}});
            schema->fields.push_back({"maximum_normalized_local_error",Type::Symbolic,{}});
            value->schema=std::move(schema);
            return typed(Type::Record,(count==3||(count==4&&arg(3)==Type::Record))&&
                (a==Type::SymbolicModel||(!complex&&a==Type::OdeModel))&&coordinates(1)&&coordinates(2),
                complex?"Use mpcomplexodesolve(symbolic_model, initial_coordinates, real_sample_times[, options(...)]).":
                "Use mpodesolve(model, initial_coordinates, sample_times[, options(...)]) with real coordinates. Precision tensor inputs must be rank-one bigint, rational or mpreal tensors.");
        }
        if(n=="ratapprox") {
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"value","input_value","absolute_error"})
                schema->fields.push_back({field,Type::Symbolic,{}});
            for(const auto* field:{"exact_for_input","denominator","maximum_denominator"})
                schema->fields.push_back({field,Type::Integer,{}});
            schema->fields.push_back({"input_kind",Type::String,{}});
            value->schema=std::move(schema);
            return typed(Type::Record,count==2&&
                (a==Type::Real||a==Type::Integer||a==Type::Symbolic||a==Type::String||
                 (precisionScalarType(a)&&!complexPrecisionType(a)))&&b==Type::Integer,
                "Use ratapprox(real_scalar, maximum_denominator).");
        }
        if(n=="exactbinary")
            return typed(Type::Symbolic,count==1&&(a==Type::Real||a==Type::Integer),
                "Use exactbinary(real_value) to recover the exact stored binary64 fraction.");
        if(n=="vpa") {
            if(count) {
                const auto& input=value->children.front();
                value->schema=input->schema;
                bool complex=a==Type::Complex||complexPrecisionType(a);
                if(input->kind==ExprKind::StringLiteral) {
                    for(const auto& token:lex(input->text).tokens) {
                        const auto name=input->text.substr(token.span.offset,token.span.length);
                        if(name=="I")complex=true;
                        const auto binding=m_bindings.find(name);
                        if(binding!=m_bindings.end()&&binding->second.schema&&binding->second.schema->symbolicComplex)
                            complex=true;
                    }
                }
                if(complex) {
                    auto schema=std::make_shared<ValueSchema>();
                    schema->symbolicComplex=true;
                    value->schema=std::move(schema);
                }
            }
            const auto result=(a==Type::SymbolicElement||a==Type::Pentarnion||a==Type::Element)?Type::SymbolicElement:
                (a==Type::SymbolicMatrix||a==Type::RealMatrix)?Type::SymbolicMatrix:Type::Symbolic;
            const bool input=a==Type::String||a==Type::Symbolic||a==Type::Complex||scalarType(a)||precisionScalarType(a)||
                result!=Type::Symbolic;
            const bool precisionArguments=count==2||
                (count==3&&(arg(2)==Type::Record||arg(2)==Type::String))||
                (count==4&&arg(2)==Type::Record&&arg(3)==Type::String);
            return typed(result,input&&b==Type::Integer&&precisionArguments,
                "Use vpa(expression, digits[, options(bindings)][, rounding_policy]).");
        }
        if(n=="evalf") {
            const bool scalar=a==Type::Symbolic||scalarType(a)||a==Type::Complex||precisionScalarType(a);
            const bool matrix=a==Type::SymbolicMatrix||a==Type::RealMatrix;
            const bool element=a==Type::SymbolicElement||a==Type::Element||a==Type::Pentarnion;
            if(count)value->schema=value->children[0]->schema;
            const bool complex=a==Type::Complex||complexPrecisionType(a)||(value->schema&&value->schema->symbolicComplex);
            const Type result=matrix?Type::RealMatrix:element?
                (a==Type::Element||(value->schema&&value->schema->algebra)?Type::Element:Type::Pentarnion):
                complex?Type::Complex:Type::Real;
            return typed(result,(scalar||matrix||element)&&(count==1||(count==2&&b==Type::Record)),
                "Use evalf(expression[, options(bindings)]).");
        }
        if(n=="symexactmatrix") {
            const bool explicitDomain=count==2&&b==Type::String&&
                value->children[1]->kind==ExprKind::StringLiteral&&
                (value->children[1]->text=="real"||value->children[1]->text=="complex");
            if(explicitDomain&&value->children[1]->text=="complex") {
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=true;
                value->schema=std::move(schema);
            }
            return typed(Type::SymbolicMatrix,a==Type::String&&(count==1||explicitDomain),
                "Use symexactmatrix(\"[a,b;c,d]\"[, \"real\" or \"complex\"]) with closed exact scalar source.");
        }
        if(n=="symoperator")
            return typed(Type::SymbolicMatrix,count==2&&a==Type::SymbolicElement&&b==Type::String,
                "Use symoperator(symbolic_element, \"left\" or \"right\").");
        if(n=="symexact"||n=="symdecimal"){
            auto result=a==Type::Pentarnion||a==Type::Element||a==Type::SymbolicElement?Type::SymbolicElement:
                a==Type::RealMatrix||a==Type::SymbolicMatrix?Type::SymbolicMatrix:Type::Symbolic;
            if(count)value->schema=value->children[0]->schema;
            if(a==Type::Complex) {
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=true;
                value->schema=std::move(schema);
            }
            if(count==1&&a==Type::Pentarnion&&!requireSymbolicPentarnionContext(value->span))return Type::Invalid;
            return typed(result,count==1&&(scalarType(a)||precisionScalarType(a)||result!=Type::Symbolic||a==Type::Symbolic||
                a==Type::Complex||a==Type::String),
                "Use symexact with a real or complex scalar, matrix, explicit algebra element or exact scalar string.");
        }
        if(n=="symelement") {
            const bool namedAlgebra=count==2&&b==Type::Algebra;
            const bool gammaOptions=count==2&&b==Type::Record;
            const bool valid=a==Type::String&&(count==1||namedAlgebra||gammaOptions);
            if(namedAlgebra)value->schema=value->children[1]->schema;
            const bool explicitGamma=gammaOptions&&value->children[1]->schema&&
                std::any_of(value->children[1]->schema->fields.begin(),value->children[1]->schema->fields.end(),
                    [](const SchemaField& field){return field.name=="gamma";});
            if(valid&&!namedAlgebra&&!explicitGamma&&!requireSymbolicPentarnionContext(value->span))return Type::Invalid;
            return typed(Type::SymbolicElement,valid,
                "Use symelement(\"prefix\"[, algebra or options(gamma=exactScalar)]).");
        }
        if(n=="symfromcomponents") {
            if(count==1&&!requireSymbolicPentarnionContext(value->span))return Type::Invalid;
            if(b==Type::Algebra)value->schema=value->children[1]->schema;
            if(b==Type::String&&value->children[1]->kind==ExprKind::StringLiteral) {
                try {
                    auto schema=std::make_shared<ValueSchema>();
                    schema->algebra=algebra::universal::fromJson(value->children[1]->text);
                    value->schema=std::move(schema);
                } catch(const algebra::universal::Error& error) {
                    add("E2560",error.what(),value->span);
                    return Type::Invalid;
                }
            }
            return typed(Type::SymbolicElement,(a==Type::Symbolic||a==Type::SymbolicMatrix||a==Type::RealMatrix)&&
                (count==1||(count==2&&(b==Type::Algebra||b==Type::Record||
                 (b==Type::String&&value->children[1]->kind==ExprKind::StringLiteral)))),
                "Use symfromcomponents(vector[, algebra definition, literal definition JSON, or gamma options]).");
        }
        if(n=="symeq")return typed(Type::SymbolicEquation,count==2&&(a==Type::Symbolic||scalarType(a))&&
            (b==Type::Symbolic||scalarType(b)),"Use symeq(leftScalar, rightScalar).");
        if(n=="symcomponents")return typed(Type::SymbolicMatrix,count==1&&a==Type::SymbolicElement,"Use symcomponents with a symbolic algebra element.");
        if(n=="fdemodel") {
            const auto initial=count>=2?arg(count-2):Type::Invalid;
            const auto validInitial=scalarType(initial)||precisionScalarType(initial)||initial==Type::RealMatrix||
                initial==Type::Tensor||initial==Type::Symbolic||initial==Type::SymbolicMatrix||
                initial==Type::SymbolicElement||initial==Type::Pentarnion||initial==Type::Element||initial==Type::String;
            const bool rightHandSide=scalarType(a)||symbolicType(a)||a==Type::RealMatrix;
            const bool valid=validInitial&&((count==3&&a==Type::OdeModel&&arg(2)==Type::Record)||
                (count==5&&rightHandSide&&(b==Type::Symbolic||b==Type::SymbolicMatrix)&&arg(2)==Type::Symbolic&&arg(4)==Type::Record));
            if(valid) {
                auto schema=std::make_shared<ValueSchema>();
                for(const auto* key:{"format","operator","alpha","lower_terminal","original_source","caputo_descriptor"})
                    schema->fields.push_back({key,Type::String,{}});
                schema->fields.push_back({"initial",initial,value->children[count-2]->schema});
                schema->fields.push_back({"equations",Type::SymbolicMatrix,{}});
                schema->fields.push_back({"coordinate_count",Type::Integer,{}});
                value->schema=std::move(schema);
            }
            return typed(Type::Record,valid,"Use fdemodel(model,initial,options) or fdemodel(rhs,states,time,initial,options).");
        }
        if(n=="caputodiff") {
            const auto fixed=[](Type t){return scalarType(t)||precisionScalarType(t)||t==Type::String||t==Type::Symbolic;};
            return typed(a==Type::SymbolicMatrix||a==Type::RealMatrix?Type::SymbolicMatrix:Type::Symbolic,
                count==4&&(fixed(a)||a==Type::SymbolicMatrix||a==Type::RealMatrix)&&
                b==Type::Symbolic&&fixed(arg(2))&&fixed(arg(3)),
                "Use caputodiff(expression,time,alpha,lower_terminal).");
        }
        if(n=="symode")return typed(Type::SymbolicModel,(count==1&&a==Type::OdeModel)||
            (count==3&&(a==Type::SymbolicElement||a==Type::SymbolicMatrix||a==Type::Symbolic)&&
             (b==Type::SymbolicMatrix||b==Type::Symbolic)&&arg(2)==Type::Symbolic),"Use symode(model) or symode(rhs, states, time).");
        if(n=="symcoords")return typed(Type::SymbolicChart,count>=2&&count<=3&&
            (a==Type::SymbolicModel||a==Type::SymbolicMatrix)&&b==Type::String&&(count==2||arg(2)==Type::Record),
            "Use symcoords(model, \"chart\"[, options]).");
        if(n=="symtransform")
            return typed(Type::SymbolicModel,(count==2||(count==3&&arg(2)==Type::Record))&&
                a==Type::SymbolicModel&&b==Type::SymbolicChart,
                "Use symtransform(model, chart[, options(clock_rate=..., time=...)]).");
        if(n=="symcompose"&&a==Type::SymbolicChart)return typed(Type::SymbolicChart,count==2&&b==Type::SymbolicChart,"Use symcompose(outerChart, innerChart).");
        if(n=="symcompose")return typed(a,count==3&&supported(a)&&(b==Type::Symbolic||b==Type::SymbolicMatrix)&&
            (arg(2)==Type::Symbolic||arg(2)==Type::SymbolicMatrix),"Use symcompose(expression, formals, actuals).");
        if(n=="symresidual")return typed(Type::SymbolicMatrix,count==2&&a==Type::SymbolicModel&&b==Type::SymbolicMatrix,"Use symresidual(model, candidate).");
        if(n=="symmetric")return typed(Type::SymbolicMatrix,count==1&&a==Type::SymbolicChart,"Use symmetric(chart).");
        if(n=="symmap")return typed(Type::RealMatrix,count>=2&&count<=3&&a==Type::SymbolicChart&&b==Type::Record&&
            (count==2||arg(2)==Type::String),"Use symmap(chart, options(bindings)[, \"inverse\"]).");
        if(n=="symcode")return typed(Type::String,(count==1||count==2)&&a==Type::SymbolicModel&&(count==1||b==Type::String),"Use symcode(model[, name]).");
        if(n=="symsolve") {
            auto schema=std::make_shared<ValueSchema>();
            schema->fields={{"t",Type::RealSeries,{}},{"values",Type::RealMatrix,{}},
                {"guard_monitoring",Type::String,{}},{"monitored_guards",Type::Integer,{}}};
            value->schema=std::move(schema);
            return typed(Type::Record,count==3&&a==Type::SymbolicModel&&b==Type::RealMatrix&&arg(2)==Type::Record,"Use symsolve(model, initial, options).");
        }
        if(n=="symassume"||n=="assume")return typed(a,count==3&&supported(a)&&b==Type::Symbolic&&arg(2)==Type::String,
            "Use assume(expression, conditionExpression, \"nonzero\"|\"positive\"|\"nonnegative\").");
        if(n=="symzero")return typed(Type::String,count==1&&
            (a==Type::Symbolic||a==Type::SymbolicElement||a==Type::SymbolicMatrix),
            "Use symzero(symbolic_scalar_or_coordinates).");
        if(n=="symlatex")return typed(Type::String,count==1&&(supported(a)||a==Type::SymbolicChart||precisionScalarType(a)),"Use symlatex(symbolicValue).");
        if(n=="symtext"&&precisionScalarType(a))return typed(Type::String,count==1,"Use symtext(value).");
        if(a==Type::GaussianRational&&count==1&&(n=="realpart"||n=="imagpart"||n=="conj")) {
            if(n=="conj")value->schema=value->children.front()->schema;
            return n=="conj"?Type::GaussianRational:Type::Rational;
        }
        if(pointScalarType(a)&&count==1) {
            static constexpr std::string_view realFunctions[]{
                "sqrt","exp","expm1","log","log10","log2","log1p","sin","cos","tan","asin","acos","atan",
                "sinh","cosh","tanh","asinh","acosh","atanh","abs","floor","ceil","trunc","round","fix",
                "cbrt","erf","erfc","sign","cot","sec","csc","coth","sech","csch","conj","arg","realpart","imagpart"};
            static constexpr std::string_view complexFunctions[]{
                "sqrt","exp","log","log10","sin","cos","tan","asin","acos","atan","sinh","cosh","tanh",
                "asinh","acosh","atanh","abs","conj","arg","realpart","imagpart"};
            const bool complex=a==Type::MpComplex;
            const auto found=[&](const auto& names){return std::find(std::begin(names),std::end(names),n)!=std::end(names);};
            if(complex?found(complexFunctions):found(realFunctions)) {
                const bool realResult=n=="abs"||n=="arg"||n=="realpart"||n=="imagpart";
                if(complex&&!realResult)value->schema=value->children.front()->schema;
                return complex&&!realResult?Type::MpComplex:Type::MpReal;
            }
        }
        if(symbolic::jacobiName(n) && (scalarType(a) || a == Type::Symbolic || b == Type::Symbolic || count != 2)) {
            const auto realArgument=[](Type type){return scalarType(type)||type==Type::Symbolic;};
            const bool valid=count==2&&realArgument(a)&&realArgument(b)&&
                std::none_of(value->children.begin(),value->children.end(),[](const auto& child){
                    return child->schema&&child->schema->symbolicComplex;
                });
            return typed(a==Type::Symbolic||b==Type::Symbolic?Type::Symbolic:Type::Real,valid,
                "Jacobi functions take two real inputs, (u,m), with m in [0,1].");
        }
        const bool binaryMath=n=="atan2"||n=="hypot";
        const bool elementary=algebra::scalar_math::hasRealUnary(n)||n=="arg"||n=="conj"||
            n=="realpart"||n=="imagpart"||binaryMath;
        if(elementary&&(supported(a)||(binaryMath&&supported(b)))) {
            const auto scalar=[](Type type){return scalarType(type)||type==Type::Symbolic||type==Type::Complex;};
            for(const auto& child:value->children) {
                if(child->type==Type::SymbolicElement)
                    return typed(Type::Invalid,false,
                        "Elementary functions of a formal algebra element require numerical coefficients. Use symnumeric with bindings first.");
            }
            const bool complexArgument=std::any_of(value->children.begin(),value->children.end(),
                [](const ExprPtr& argument){return argument->type==Type::Complex||
                    (argument->schema&&argument->schema->symbolicComplex);});
            if(complexArgument&&binaryMath)
                return typed(Type::Invalid,false,n=="atan2"?
                    "atan2 requires two real coordinates. Use arg for a complex value.":
                    "hypot requires two real coordinates.");
            if(complexArgument&&!binaryMath&&!algebra::scalar_math::hasComplexUnary(n)&&
               n!="arg"&&n!="conj"&&n!="realpart"&&n!="imagpart")
                return typed(Type::Invalid,false,"This symbolic elementary function is unavailable for complex values.");
            const bool valid=binaryMath?count==2&&scalar(a)&&scalar(b):count==1&&a==Type::Symbolic;
            if(valid&&complexArgument) {
                auto schema=std::make_shared<ValueSchema>();
                schema->symbolicComplex=true;
                value->schema=std::move(schema);
            }
            return typed(Type::Symbolic,valid,"This function requires symbolic scalar arguments.");
        }
        if(!supported(a))return {};
        if(count)value->schema=value->children[0]->schema;
        if(n=="symtext")return typed(Type::String,count==1,"Use symtext(symbolicValue).");
        if(n=="symnumeric") {
            Type result=value->schema&&value->schema->symbolicComplex?Type::Complex:Type::Real;
            if(a==Type::SymbolicMatrix)result=Type::RealMatrix;
            if(a==Type::SymbolicElement)result=value->schema&&value->schema->algebra?Type::Element:Type::Pentarnion;
            return typed(result,(a==Type::Symbolic||a==Type::SymbolicMatrix||a==Type::SymbolicElement)&&
                (count==1||(count==2&&b==Type::Record)),"Use symnumeric(expression[, options(bindings)]).");
        }
        if(n=="expand"||n=="symexpand"||n=="simplify"||n=="symsimplify"||n=="factor"||n=="symfactor")
            return typed(a,count==1,"This operation requires one symbolic expression.");
        if(n=="collect"||n=="symcollect"||n=="diff"||n=="symdiff")
            return typed(a,count==2&&(b==Type::Symbolic||b==Type::String),"Use this operation with an expression and a symbol.");
        if(n=="subs"||n=="symsubs")
            return typed(a,count==3&&(b==Type::Symbolic||b==Type::String)&&
                (arg(2)==Type::Symbolic||scalarType(arg(2))),"Use subs(expression, variable, replacement).");
        if(n=="jacobian"||n=="symjacobian")return typed(Type::SymbolicMatrix,(a==Type::SymbolicModel&&count==1)||(count==2&&(b==Type::Symbolic||b==Type::SymbolicMatrix)),"Use jacobian(expressions, variables) or symjacobian(model).");
        if(n=="linsolve"||n=="symlinsolve")return typed(Type::SymbolicMatrix,count==2&&a==Type::SymbolicMatrix&&b==Type::SymbolicMatrix,"Use symlinsolve(matrix, rhs).");
        return {};
    }
