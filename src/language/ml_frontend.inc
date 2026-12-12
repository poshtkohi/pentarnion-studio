    static bool mlAlgebraEntry(Type entry) {
        return entry==Type::Pentarnion||entry==Type::Element||entry==Type::Complex;
    }

    static bool mlFloating(const MlTensorSchema& schema) {
        return (schema.entry==Type::Invalid||schema.entry==Type::Real||mlAlgebraEntry(schema.entry))&&
            (schema.dtype.empty()||schema.dtype=="float32"||schema.dtype=="float64");
    }

    static bool mlCompatibleEntry(const MlTensorSchema& left,const MlTensorSchema& right) {
        return (left.entry==Type::Invalid||right.entry==Type::Invalid||left.entry==right.entry)&&
            (left.dtype.empty()||right.dtype.empty()||left.dtype==right.dtype)&&
            (!left.algebra||!right.algebra||left.algebra->hash()==right.algebra->hash())&&
            (!left.gamma||!right.gamma||left.gamma==right.gamma);
    }

    static MlTensorSchema mlDescriptor(const ExprPtr& expression) {
        return expression->schema&&expression->schema->ml?*expression->schema->ml:MlTensorSchema{};
    }

    static std::shared_ptr<ValueSchema> mlValueSchema(MlTensorSchema descriptor) {
        auto schema=std::make_shared<ValueSchema>();
        schema->ml=std::make_shared<MlTensorSchema>(std::move(descriptor));
        return schema;
    }

    Statement mlTypedDeclaration() {
        const auto beginning=advance();
        const auto type=text(beginning)=="mlmodel"?Type::MlModel:Type::MlTensor;
        const auto identifier=name();
        const std::string spelling(text(identifier));
        const bool fresh=!protectedName(identifier)&&!m_bindings.contains(spelling);
        if(!fresh)add("E1203","An ML declaration needs a new unprotected name.",identifier.span);
        expect("=");
        auto value=initializer();
        const auto actual=check(value);
        if(actual!=type&&actual!=Type::Invalid)
            add("E2780","Use an expression of type "+std::string(typeName(type))+" to initialize this variable.",value->span);
        if(fresh){
            m_bindings.emplace(spelling,Binding{type,identifier.span,{},{},value->schema});
            m_result.symbols.push_back({spelling,type,identifier.span,{},{},value->schema});
        }
        Statement result;
        result.kind=StatementKind::Declaration;
        result.name=spelling;
        result.nameSpan=identifier.span;
        result.declaredType=type;
        result.declaredSchema=value->schema;
        result.expression=std::move(value);
        result.span=terminate(beginning.span,result.expression->span);
        return result;
    }

    static MlTensorSchema::Dimensions mlDimensions(const std::vector<std::size_t>& shape) {
        return {shape.begin(),shape.end()};
    }

    static bool mlShapeVector(Type type) {
        return type==Type::RealMatrix||type==Type::IntegerRange||type==Type::RealRange;
    }

    static std::optional<MlTensorSchema::Dimensions> mlBroadcastShape(
            const MlTensorSchema& left,const MlTensorSchema& right) {
        if(!left.dimensions||!right.dimensions)return std::nullopt;
        const auto& a=*left.dimensions;
        const auto& b=*right.dimensions;
        const auto rank=std::max(a.size(),b.size());
        MlTensorSchema::Dimensions result(rank);
        for(std::size_t i=0;i<rank;++i){
            const std::optional<std::size_t> x=i<a.size()?a[a.size()-1-i]:1;
            const std::optional<std::size_t> y=i<b.size()?b[b.size()-1-i]:1;
            if(x&&x!=1)result[rank-1-i]=x;
            else if(y&&y!=1)result[rank-1-i]=y;
            else if(x==1)result[rank-1-i]=y;
            else if(y==1)result[rank-1-i]=x;
        }
        return result;
    }

    static bool mlBroadcastCompatible(const MlTensorSchema& left,const MlTensorSchema& right) {
        if(!left.dimensions||!right.dimensions)return true;
        const auto& a=*left.dimensions;
        const auto& b=*right.dimensions;
        for(std::size_t i=0;i<std::min(a.size(),b.size());++i){
            const auto x=a[a.size()-1-i],y=b[b.size()-1-i];
            if(x&&y&&x!=1&&y!=1&&x!=y)return false;
        }
        return true;
    }

    std::optional<MlTensorSchema> mlPageMatmulSchema(MlTensorSchema a,MlTensorSchema b,
            SourceSpan span,std::string_view diagnostic) {
        const auto bad=[&](std::string message)->std::optional<MlTensorSchema>{
            if(!diagnostic.empty())add(diagnostic,std::move(message),span);
            return {};
        };
        if(!mlTrainableFloat(a)||!mlTrainableFloat(b)||
            (!a.dtype.empty()&&!b.dtype.empty()&&a.dtype!=b.dtype))
            return bad("Paged ML multiplication needs real floating operands of the same dtype.");
        if((a.dimensions&&a.dimensions->size()<2)||(b.dimensions&&b.dimensions->size()<2))
            return bad("Paged ML multiplication needs at least two dimensions per operand.");
        auto result=mlModelFloat();
        result.arrayHost=Type::Tensor;
        result.dtype=a.dtype.empty()?b.dtype:a.dtype;
        if(a.dimensions&&b.dimensions){
            auto& left=*a.dimensions;
            auto& right=*b.dimensions;
            const auto rows=left[left.size()-2],innerLeft=left.back();
            const auto innerRight=right[right.size()-2],columns=right.back();
            if(innerLeft&&innerRight&&innerLeft!=innerRight)
                return bad("The trailing matrix axes have incompatible inner extents.");
            left.resize(left.size()-2);
            right.resize(right.size()-2);
            if(!mlBroadcastCompatible(a,b))return bad("The leading page axes cannot broadcast.");
            result.dimensions=mlBroadcastShape(a,b);
            result.dimensions->push_back(rows);
            result.dimensions->push_back(columns);
        }
        return result;
    }

    static std::optional<std::size_t> mlCoordinateCount(const MlTensorSchema& info) {
        if(info.entry==Type::Pentarnion)return 5;
        if(info.entry==Type::Complex)return 2;
        if(info.entry==Type::Element&&info.algebra)return info.algebra->dimension();
        return {};
    }

    static bool mlAlgebraCall(std::string_view name) {
        return name=="mladd"||name=="mlsub"||name=="mlalgmul"||name=="mlcoords"||
            name=="mlwrap"||name=="coordinate_mse"||name=="mlscale";
    }

    std::optional<MlTensorSchema> mlAlgebraSchema(std::string_view name,const MlTensorSchema& left,
        const MlTensorSchema* right,SourceSpan span,std::string_view diagnostic) {
        const auto bad=[&](std::string message)->std::optional<MlTensorSchema>{
            if(!diagnostic.empty())add(diagnostic,std::move(message),span);
            return {};
        };
        if(!mlFloating(left)||(right&&!mlFloating(*right)))
            return bad(std::string(name)+" requires float32 or float64 ML tensors.");
        if(name=="mlcoords"){
            if(left.entry==Type::Real)return left;
            auto output=mlModelFloat();
            output.arrayHost=Type::Tensor;
            output.dtype=left.dtype;
            if(left.entry!=Type::Invalid&&left.dimensions){
                output.dimensions=left.dimensions;
                output.dimensions->push_back(mlCoordinateCount(left));
            }
            return output;
        }
        if(!right)return {};
        if(!left.dtype.empty()&&!right->dtype.empty()&&left.dtype!=right->dtype)
            return bad("The input dtypes must match.");
        const auto dtype=left.dtype.empty()?right->dtype:left.dtype;
        if(name=="mlscale"){
            if(!mlTrainableFloat(left)||(left.dimensions&&!left.dimensions->empty()))
                return bad("The first argument to mlscale(theta,tensor) must be a rank-zero real floating ML tensor.");
            auto output=*right;
            output.dtype=dtype;
            return output;
        }
        if(name=="mlwrap"){
            if(!mlTrainableFloat(left)||(right->entry!=Type::Invalid&&!mlAlgebraEntry(right->entry)))
                return bad("Use mlwrap(real_coordinates,algebra_tensor).");
            auto output=*right;
            output.dtype=dtype;
            output.dimensions.reset();
            if(left.dimensions){
                if(left.dimensions->empty())return bad("ML algebra wrapping requires a trailing coordinate axis.");
                const auto expected=mlCoordinateCount(*right);
                if(const auto actual=left.dimensions->back();actual&&expected&&actual!=expected)
                    return bad("The trailing coordinate dimension must equal the declared algebra dimension.");
                output.dimensions=left.dimensions;
                output.dimensions->pop_back();
                if(!right->dimensions||right->dimensions->size()!=output.dimensions->size())
                    output.arrayHost=Type::Tensor;
            }else output.arrayHost=Type::Tensor;
            return output;
        }
        if(!mlCompatibleEntry(left,*right))
            return bad("ML operands must have matching entry kind, basis, algebra definition and family gamma.");
        if(name=="coordinate_mse"){
            if(!mlModelSameShape(left,*right))
                return bad("Coordinate MSE requires identical logical shapes. Loss broadcasting is forbidden.");
            auto output=mlModelFloat();
            output.dtype=dtype;
            output.dimensions=MlTensorSchema::Dimensions{};
            return output;
        }
        if(name=="mlalgmul"&&((left.entry!=Type::Invalid&&!mlAlgebraEntry(left.entry))||
                               (right->entry!=Type::Invalid&&!mlAlgebraEntry(right->entry))))
            return bad("Use mlalgmul(left,right) with two algebra-valued ML tensors.");
        if(!mlBroadcastCompatible(left,*right))
            return bad("The logical ML tensor shapes are not broadcast-compatible.");
        auto output=left.entry==Type::Invalid?*right:left;
        if(!output.algebra)output.algebra=right->algebra;
        if(!output.gamma)output.gamma=right->gamma;
        output.dtype=dtype;
        output.dimensions=mlBroadcastShape(left,*right);
        if(left.dimensions&&left.dimensions->empty())output.arrayHost=right->arrayHost;
        else if(right->arrayHost==Type::Tensor&&(!right->dimensions||!right->dimensions->empty()))
            output.arrayHost=Type::Tensor;
        return output;
    }

    Type checkMlBinary(const ExprPtr& value,Type left,Type right) {
        if(left!=Type::MlTensor||right!=Type::MlTensor||(value->text!="+"&&value->text!="-")){
            add("E2780","ML tensors support + and - with another ML tensor. Use mlalgmul for ordered algebra products.",value->span);
            return Type::Invalid;
        }
        const auto a=mlDescriptor(value->children[0]),b=mlDescriptor(value->children[1]);
        const auto output=mlAlgebraSchema(value->text=="+"?"mladd":"mlsub",a,&b,value->span,"E2780");
        if(!output)return Type::Invalid;
        value->schema=mlValueSchema(*output);
        return Type::MlTensor;
    }

    std::optional<Type> checkMlCall(const ExprPtr& value) {
        if(m_options.languageVersion!="0.2")return {};
        const auto& name=value->text;
        const auto& args=value->children;
        const auto n=args.size();
        const auto bad=[&](std::string message){
            add("E2780",std::move(message),value->span);
            return Type::Invalid;
        };
        const auto resultRecord=[&](std::initializer_list<std::pair<const char*,Type>> fields){
            auto schema=std::make_shared<ValueSchema>();
            for(const auto& [field,type]:fields)schema->fields.push_back({field,type,{}});
            value->schema=std::move(schema);
            return Type::Record;
        };
        const auto takesMl=[&](std::size_t index){return index<n&&args[index]->type==Type::MlTensor;};
        const auto mlResult=[&](MlTensorSchema info){
            value->schema=mlValueSchema(std::move(info));
            return Type::MlTensor;
        };

        if(name=="mltreeplan"){
            if(n!=9||hasNamedArguments(value)||args.back()->type!=Type::Record||
                !std::all_of(args.begin(),args.end()-1,[](const auto& arg){return arg->type==Type::RealMatrix;}))
                return bad("Use mltreeplan(kind,left_child,right_child,token,node_offset,root,coefficient,term_offset,options(...)).");
            if(const auto& options=args.back()->schema;options){
                for(const auto& field:options->fields)
                    if(field.type!=Type::Integer||(field.name!="vocabulary"&&field.name!="width"&&
                        field.name!="depth"&&field.name!="terms"))
                        return bad("Tree plan options are integer vocabulary, width, depth and terms.");
            }
            auto tensor=std::make_shared<ValueSchema>();
            tensor->tensorEntryType=Type::Real;
            auto schema=std::make_shared<ValueSchema>();
            for(auto field:{"tokens","left","right","branches","roots","term_roots","term_weights"})
                schema->fields.push_back({field,Type::Tensor,tensor});
            for(auto field:{"samples","width","depth","terms","vocabulary"})
                schema->fields.push_back({field,Type::Integer,{}});
            value->schema=std::move(schema);
            return Type::Record;
        }
        if(name=="mlpagematmul"){
            if(n!=2||hasNamedArguments(value)||!takesMl(0)||!takesMl(1))
                return bad("Use mlpagematmul(left,right) with two resident ML tensors.");
            auto result=mlPageMatmulSchema(mlDescriptor(args[0]),mlDescriptor(args[1]),value->span,"E2780");
            return result?mlResult(std::move(*result)):Type::Invalid;
        }
        if(name=="mldevices"){
            if(n||hasNamedArguments(value))return bad("Use mldevices().");
            return resultRecord({{"cpu",Type::Integer},{"cuda_count",Type::Integer},{"cuda_capable",Type::Integer},
                {"auto_device",Type::String},{"backend",Type::String}});
        }

        if(name=="mltensor"){
            if(n<1||n>2||hasNamedArguments(value)||(n==2&&args[1]->type!=Type::Record))
                return bad("Use mltensor(value[, options(dtype=...,device=...)]).");
            const auto& input=*args[0];
            MlTensorSchema info;
            switch(input.type){
            case Type::Real: case Type::Integer: case Type::BigInteger:
            case Type::Pentarnion: case Type::Element: case Type::Complex:
                info.entry=input.type;
                info.dimensions=MlTensorSchema::Dimensions{};
                break;
            case Type::RealMatrix: case Type::PentarnionMatrix: case Type::ElementMatrix: case Type::LogicalMatrix: {
                info.arrayHost=input.type;
                info.entry=input.type==Type::PentarnionMatrix?Type::Pentarnion:
                    input.type==Type::ElementMatrix?Type::Element:Type::Real;
                const auto shape=universalExpressionShape(args[0]);
                info.dimensions=shape.size()==2?mlDimensions(shape):MlTensorSchema::Dimensions(2);
                if(input.type==Type::LogicalMatrix)info.dtype="bool";
                break;
            }
            case Type::Tensor:
                if(!input.schema)return bad("ML import requires a typed native tensor.");
                info.entry=input.schema->tensorEntryType;
                if(!input.schema->shape.empty())info.dimensions=mlDimensions(input.schema->shape);
                break;
            default:
                return bad("Use a real matrix, real or supported algebra scalar, typed tensor or exact bigint. "
                    "Convert rationals and multiprecision values explicitly before ML import.");
            }
            if(precisionScalarType(info.entry)&&info.entry!=Type::BigInteger)
                return bad("Convert rational or multiprecision tensor coordinates explicitly before ML import.");
            if(input.kind==ExprKind::MatrixLiteral){
                for(const auto& cell:input.children){
                    if(const auto integer=universalIntegerLiteral(cell)){
                        const auto binary64=static_cast<double>(*integer);
                        if(binary64>=0x1p63||static_cast<std::int64_t>(binary64)!=*integer)
                            return bad("A native real matrix would round this integer before ML import. Use an exact bigint tensor.");
                    }
                }
            }
            if(input.schema)info.algebra=input.schema->algebra;
            if(info.entry==Type::Pentarnion)info.gamma=m_result.program.gamma;
            const bool exact=info.entry==Type::Integer||info.entry==Type::BigInteger;
            if(info.dtype.empty())info.dtype=exact?"int64":"float64";
            if(n==2&&args[1]->schema){
                for(const auto& field:args[1]->schema->fields){
                    if((field.name!="dtype"&&field.name!="device")||field.type!=Type::String)
                        return bad("ML tensor options accept only dtype and device strings.");
                    if(field.name!="dtype")continue;
                    const auto& options=*args[1];
                    const auto at=std::find(options.argumentNames.begin(),options.argumentNames.end(),"dtype");
                    if(options.kind!=ExprKind::Call||options.text!="options"||at==options.argumentNames.end()||
                       options.children[static_cast<std::size_t>(at-options.argumentNames.begin())]->kind!=ExprKind::StringLiteral)
                        return bad("Write dtype as a literal string in options(...) so ML host types can be checked.");
                    info.dtype=options.children[static_cast<std::size_t>(at-options.argumentNames.begin())]->text;
                }
            }
            if(info.dtype!="float32"&&info.dtype!="float64"&&info.dtype!="int64"&&info.dtype!="bool")
                return bad("Choose ML dtype float32, float64, int64 or bool.");
            if(mlAlgebraEntry(info.entry)&&(info.dtype=="int64"||info.dtype=="bool"))
                return bad("ML algebra coordinates require float32 or float64.");
            if(info.entry==Type::BigInteger&&info.dtype!="int64")
                return bad("Exact bigint values can enter ML through a checked int64 conversion only.");
            if(info.dtype=="int64"){info.entry=Type::BigInteger;info.arrayHost=Type::Tensor;}
            else if(info.dtype=="bool"){
                info.entry=Type::Real;
                if(info.dimensions&&info.dimensions->size()==2)info.arrayHost=Type::LogicalMatrix;
            } else if(!mlAlgebraEntry(info.entry)){
                info.entry=Type::Real;
                if(info.arrayHost==Type::LogicalMatrix)info.arrayHost=Type::RealMatrix;
            }
            return mlResult(std::move(info));
        }

        if(mlAlgebraCall(name)&&name!="mlscale"){
            const bool unary=name=="mlcoords";
            if(hasNamedArguments(value)||n!=(unary?1u:2u)||!takesMl(0)||(!unary&&!takesMl(1)))
                return bad("Use "+name+(unary?"(tensor).":"(left,right)."));
            const auto left=mlDescriptor(args[0]);
            const auto right=unary?MlTensorSchema{}:mlDescriptor(args[1]);
            auto output=mlAlgebraSchema(name,left,unary?nullptr:&right,value->span,"E2780");
            return output?mlResult(std::move(*output)):Type::Invalid;
        }

        const bool trainingUnary=name=="mltanh"||name=="mlrelu";
        const bool trainingLoss=name=="mlmse"||name=="mlbce_logits";
        if(trainingUnary||trainingLoss){
            if(hasNamedArguments(value)||!takesMl(0)||
                (trainingLoss&&(n!=2||!takesMl(1)))||(trainingUnary&&n!=1))
                return bad("Use "+name+(trainingUnary?"(tensor).":"(left,right)."));
            auto a=mlModelTensor(args[0],false);
            if(!a||!mlTrainableFloat(*a))return bad("This operation requires real floating ML tensors.");
            a->entry=Type::Real;
            if(trainingUnary)return mlResult(std::move(*a));
            const auto b=mlModelTensor(args[1],false);
            if(!b||!mlTrainableFloat(*b))return bad("This operation requires real floating ML tensors.");
            if(!a->dtype.empty()&&!b->dtype.empty()&&a->dtype!=b->dtype)
                return bad("The input dtypes must match.");
            if(a->dtype.empty())a->dtype=b->dtype;
            if(!mlModelSameShape(*a,*b))return bad("ML loss requires identical prediction and target shapes. Loss broadcasting is forbidden.");
            a->dimensions=MlTensorSchema::Dimensions{};
            return mlResult(std::move(*a));
        }


        const bool binary=name=="mlmul"||name=="mlmatmul";
        const bool reduce=name=="mlsum"||name=="mlmean";
        if(!binary&&!reduce&&name!="mlinfo"&&name!="mlhost"&&name!="mlto"&&name!="mlscale"&&
           name!="mlreshape"&&name!="mlsync")return {};
        if(hasNamedArguments(value)||!takesMl(0))
            return bad(name+" requires an ML tensor as its first argument.");
        const auto info=args[0]->schema?args[0]->schema->ml:nullptr;
        MlTensorSchema output=info?*info:MlTensorSchema{};

        if(name=="mlinfo"){
            if(n!=1)return bad("Use mlinfo(tensor).");
            return resultRecord({{"dtype",Type::String},{"device",Type::String},{"rank",Type::Integer},
                {"shape",Type::RealMatrix},{"elements",Type::Integer},{"bytes",Type::Integer},{"entry_kind",Type::String},
                {"algebra_id",Type::String},{"algebra_hash",Type::String},{"basis",Type::String},
                {"has_gamma",Type::Integer},{"gamma",Type::Real},{"coefficient_evidence",Type::String}});
        }
        if(name=="mlhost"){
            if(n<1||n>2||(n==2&&args[1]->kind!=ExprKind::StringLiteral))
                return bad("Use mlhost(tensor[, \"tensor\" or \"scalar\"]).");
            const auto form=n==2?args[1]->text:std::string{};
            if(n==2&&form!="scalar"&&form!="tensor"&&form!="matrix")
                return bad("Choose \"scalar\", \"tensor\", or \"matrix\" for explicit ML recovery.");
            if(form=="matrix"){
                if((output.dimensions&&output.dimensions->size()!=2)||
                    (info&&!mlTrainableFloat(output)))
                    return bad("Explicit matrix recovery requires a rank-two real floating ML tensor.");
                return Type::RealMatrix;
            }
            if(!info||output.entry==Type::Invalid)
                return bad("ML recovery requires a checked entry type. Import the source or call mlhost on a typed ML result.");

            const bool scalar=output.dimensions&&output.dimensions->empty();
            if(form=="scalar"||(form.empty()&&scalar)){
                if(output.dimensions&&!scalar)return bad("This ML tensor is not rank zero.");
                if(output.algebra){auto schema=std::make_shared<ValueSchema>();schema->algebra=output.algebra;value->schema=schema;}
                return output.dtype=="int64"||output.dtype=="bool"?Type::Integer:output.entry;
            }
            if(form=="tensor"&&scalar)return bad("Use scalar recovery for a rank-zero ML tensor.");
            auto schema=std::make_shared<ValueSchema>();
            schema->algebra=output.algebra;
            if(form.empty()&&output.dimensions&&output.dimensions->size()==2&&output.arrayHost!=Type::Tensor){
                if(output.arrayHost==Type::ElementMatrix)value->schema=schema;
                return output.arrayHost;
            }
            schema->tensorEntryType=output.entry;
            if(output.dimensions&&std::all_of(output.dimensions->begin(),output.dimensions->end(),[](const auto& extent){return extent.has_value();})){
                for(const auto extent:*output.dimensions)schema->shape.push_back(*extent);
            }
            value->schema=std::move(schema);
            return Type::Tensor;
        }
        if(name=="mlsync")return n==1?Type::Void:bad("Use mlsync(tensor).");
        if(name=="mlto")return n==2&&args[1]->type==Type::String?mlResult(std::move(output)):bad("Use mlto(tensor,device).");
        if(name=="mlscale"){
            if(n==2&&takesMl(1)){
                const auto right=mlDescriptor(args[1]);
                auto scaled=mlAlgebraSchema(name,output,&right,value->span,"E2780");
                return scaled?mlResult(std::move(*scaled)):Type::Invalid;
            }
            return n==2&&(args[1]->type==Type::Real||args[1]->type==Type::Integer)&&mlFloating(output)?
                mlResult(std::move(output)):bad("Use mlscale(theta,tensor) or mlscale(tensor,finite_real).");
        }

        if(binary){
            if(n!=2||!takesMl(1))return bad("Supply two ML tensors.");
            const auto right=args[1]->schema?args[1]->schema->ml:nullptr;
            if(name=="mlmatmul"){
                output.dimensions=MlTensorSchema::Dimensions(2);
                if(info&&info->dimensions&&info->dimensions->size()==2)
                    (*output.dimensions)[0]=info->dimensions->front();
                if(right&&right->dimensions&&right->dimensions->size()==2)
                    (*output.dimensions)[1]=right->dimensions->back();
                if(right&&right->arrayHost==Type::Tensor)output.arrayHost=Type::Tensor;
            } else if(info&&right){
                output.dimensions=mlBroadcastShape(*info,*right);
                if(info->dimensions&&info->dimensions->empty())output.arrayHost=right->arrayHost;
                else if(right->arrayHost==Type::Tensor&&(!right->dimensions||!right->dimensions->empty()))
                    output.arrayHost=Type::Tensor;
            }
            return mlResult(std::move(output));
        }
        if(name=="mlreshape"){
            if(n!=2||!mlShapeVector(args[1]->type))return bad("Use mlreshape(tensor,shape_vector).");
            output.arrayHost=Type::Tensor;
            output.dimensions=std::nullopt;
            if(args[1]->kind==ExprKind::MatrixLiteral){
                MlTensorSchema::Dimensions shape;
                if(args[1]->children.size()>8)return bad("An ML tensor has at most eight logical dimensions.");
                for(const auto& dim:args[1]->children){
                    const auto size=universalIntegerLiteral(dim);
                    if(!size){shape.push_back(std::nullopt);continue;}
                    if(*size<0)return bad("ML reshape dimensions must be nonnegative.");
                    shape.push_back(static_cast<std::size_t>(*size));
                }
                output.dimensions=std::move(shape);
            }
            return mlResult(std::move(output));
        }
        if(n>3||(n>1&&args[1]->type!=Type::Integer)||(n>2&&args[2]->type!=Type::Integer))
            return bad("Use "+name+"(tensor[,one_based_axis[,keep_dimension]]).");
        const auto keep=n==3?universalIntegerLiteral(args[2]):std::optional<long long>(0);
        if(!keep||(*keep!=0&&*keep!=1))return bad("keep_dimension must be the literal 0 or 1.");
        if(n==1)output.dimensions=MlTensorSchema::Dimensions{};
        else if(output.dimensions){
            auto& shape=*output.dimensions;
            const auto axis=universalIntegerLiteral(args[1]);
            if(shape.empty()||(axis&&(*axis<1||static_cast<std::size_t>(*axis)>shape.size())))
                return bad("Reduction axis is outside the one-based ML tensor rank.");
            if(axis){
                const auto selected=shape.begin()+(*axis-1);
                if(*keep)*selected=1;
                else shape.erase(selected);
            } else shape=MlTensorSchema::Dimensions(shape.size()-(*keep?0:1));
        }
        return mlResult(std::move(output));
    }
