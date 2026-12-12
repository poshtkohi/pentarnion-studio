    std::optional<Type> checkLinalgCall(const ExprPtr& value) {
        const auto& name=value->text;const auto count=value->children.size();
        const bool solve=name=="linsolve"||name=="solve_report"||name=="solveleft"||name=="solveright";
        const bool sparseOperation=name=="full"||name=="nnz"||name=="sparsemul"||name=="sparsetranspose"||name=="sparsesolve"||name=="sparse_solve_report";
        const bool decomposition=name=="det"||name=="inv"||name=="lu"||name=="qr"||name=="chol"||name=="svd"||name=="eig"||name=="schur"||name=="rank"||name=="rcond"||name=="cond";
        const bool op=name=="leftop"||name=="rightop";
        if(!solve&&!sparseOperation&&!decomposition&&!op&&name!="matmul"&&name!="tensor_contract"&&name!="tensor_reduce"&&name!="tensor_weighted_reduce"&&name!="tensor_covariance"&&name!="tensor_symmetry"&&name!="tensor_moment"&&name!="tensor_quantile"&&name!="batchmul"&&name!="sparse"&&name!="pod"&&name!="balanced_truncation"&&name!="galerkin_reduce"&&name!="pde_discretize"&&name!="pde_krylov_reduce")return {};
        // The original scalar inverse retains its algebra semantics and arity.
        if(name=="inv"&&(count==0||!matrixType(value->children[0]->type)))return {};
        bool valid=true;
        auto reject=[&](const std::string& message){add("E1961",message,value->span);valid=false;};
        auto arity=[&](std::size_t base,bool options=true){if(count!=base&&(!options||count!=base+1))reject("Incorrect linear algebra argument count; optional settings use a final options record.");if(count==base+1&&value->children.back()->type!=Type::Record&&value->children.back()->type!=Type::Invalid)reject("Linear algebra settings require an options record.");};
        if(m_options.languageVersion!="0.2")reject("Advanced linear algebra requires language 0.2.");
        if(hasNamedArguments(value))reject("Use positional matrix arguments and a final typed options record.");
        auto inputType=[&](std::size_t index){return index<count?value->children[index]->type:Type::Invalid;};
        auto array=[&](std::size_t index,bool scalar=false){const auto type=inputType(index);if(type!=Type::Invalid&&!matrixType(type)&&!rangeType(type)&&!(scalar&&(scalarType(type)||type==Type::Pentarnion)))reject("This linear algebra argument must be a numeric matrix or range.");};
        auto realArray=[&](std::size_t index,bool scalar=false){array(index,scalar);if(pentarnionType(inputType(index)))reject("Real decomposition/solve required; use explicit leftop/rightop and solveleft/solveright for Pentarnion operators.");};
        auto promoted=[&](Type a,Type b){return pentarnionType(a)||pentarnionType(b)?Type::PentarnionMatrix:Type::RealMatrix;};
        auto fieldType=[](const std::shared_ptr<const ValueSchema>& schema,std::string_view field){if(schema)for(const auto& item:schema->fields)if(item.name==field)return item.type;return Type::Invalid;};
        auto sparseElement=[&](std::size_t index){return index<count&&fieldType(value->children[index]->schema,"values")==Type::PentarnionMatrix?Type::PentarnionMatrix:Type::RealMatrix;};
        auto sparseSchema=[](Type entries){auto schema=std::make_shared<ValueSchema>();schema->fields={{"format",Type::String,{}},{"rows",Type::Integer,{}},{"columns",Type::Integer,{}},{"row_indices",Type::RealMatrix,{}},{"column_pointers",Type::RealMatrix,{}},{"values",entries,{}}};return schema;};
        auto record=[&](std::size_t index){if(inputType(index)!=Type::Record&&inputType(index)!=Type::Invalid)reject("Sparse operations require a canonical sparse record.");};
        using Axes=std::vector<std::size_t>;
        auto axes=[&](std::size_t arg,const std::vector<std::size_t>& input)
            -> std::optional<Axes> {
            const auto& selectors=value->children[arg];
            if(inputType(arg)!=Type::Integer&&inputType(arg)!=Type::RealMatrix&&inputType(arg)!=Type::Invalid)
                reject("This tensor operation requires an integer axis or a real axis vector.");
            if(selectors->kind==ExprKind::MatrixLiteral&&
               (selectors->children.empty()||(selectors->rows!=1&&selectors->columns!=1))) {
                reject("This tensor operation requires nonempty axis vectors.");
                return {};
            }
            const auto candidates=selectors->kind==ExprKind::MatrixLiteral?
                selectors->children:std::vector<ExprPtr>{selectors};
            Axes selected;
            for(const auto& candidate:candidates) {
                const auto literal=universalIntegerLiteral(candidate);
                if(!literal)return {};
                if(*literal<1||*literal>8||(!input.empty()&&static_cast<std::size_t>(*literal)>input.size())) {
                    reject("Tensor axis lies outside the tensor rank.");
                    return {};
                }
                const auto index=static_cast<std::size_t>(*literal-1);
                if(std::find(selected.begin(),selected.end(),index)!=selected.end()) {
                    reject("Tensor axis vectors must not repeat an axis.");
                    return {};
                }
                selected.push_back(index);
            }
            return selected;
        };
        if(name=="tensor_symmetry") {
            const auto descriptor=count?value->children[0]->schema:nullptr;
            if(count!=3||inputType(0)!=Type::Tensor||!descriptor||
               !precisionScalarType(descriptor->tensorEntryType)||inputType(2)!=Type::String) {
                reject("Use tensor_symmetry(T,[a,b],mode) with a dedicated precision tensor and a string mode.");
                return Type::Invalid;
            }
            const auto& mode=value->children[2];
            if(mode->kind==ExprKind::StringLiteral&&mode->text!="symmetric"&&mode->text!="alternating")
                reject("Use symmetric or alternating as the tensor symmetry mode.");
            const auto selected=axes(1,descriptor->shape);
            if(selected&&(selected->size()!=2||
               (!descriptor->shape.empty()&&descriptor->shape[(*selected)[0]]!=descriptor->shape[(*selected)[1]])))
                reject("Tensor symmetry requires two distinct axes with equal extents.");
            const auto type=descriptor->tensorEntryType;
            value->schema=tensorSchema(type==Type::BigInteger?Type::Rational:type,descriptor->shape);
            return valid?Type::Tensor:Type::Invalid;
        }
        if(name=="tensor_covariance") {
            const auto descriptor=count?value->children[0]->schema:nullptr;
            if(!descriptor||inputType(0)!=Type::Tensor||!precisionScalarType(descriptor->tensorEntryType)||
               (!descriptor->shape.empty()&&descriptor->shape.size()!=2)||(count!=1&&count!=2)||
               (count==2&&inputType(1)!=Type::String)) {
                reject("Use tensor_covariance(T[,\"sample\" or \"population\"]) with a rank-two precision tensor.");
                return Type::Invalid;
            }
            Axes shape;
            if(!descriptor->shape.empty())shape.assign(2,descriptor->shape[1]);
            const auto type=descriptor->tensorEntryType;
            value->schema=tensorSchema(type==Type::BigInteger?Type::Rational:type,std::move(shape));
            return valid?Type::Tensor:Type::Invalid;
        }
        if(name=="tensor_reduce"||name=="tensor_moment"||name=="tensor_quantile"||name=="tensor_weighted_reduce") {
            const bool moment=name=="tensor_moment",quantile=name=="tensor_quantile";
            const bool weighted=name=="tensor_weighted_reduce";
            const auto required=weighted?4u:3u;
            arity(required,false);
            if(count!=required||inputType(0)!=Type::Tensor||!value->children[0]->schema) {
                reject("Tensor reductions require a dedicated precision tensor and an axis selector.");
                return Type::Invalid;
            }
            const auto& tensor=value->children[0]->schema;
            const auto& operation=value->children[weighted?2u:1u];
            if(weighted) {
                const auto& weights=value->children[1]->schema;
                if(inputType(1)!=Type::Tensor||!weights||
                   (weights->tensorEntryType!=Type::BigInteger&&weights->tensorEntryType!=Type::Rational)||
                   (!weights->shape.empty()&&weights->shape.size()!=1)||
                   operation->kind!=ExprKind::StringLiteral||(operation->text!="mean"&&operation->text!="variance")) {
                    reject("Use tensor_weighted_reduce(T,W,\"mean\" or \"variance\",axes) with rank-one exact real weights.");
                    return Type::Invalid;
                }
            }
            const auto entry=tensor->tensorEntryType;
            const auto type=language::precisionReductionType(entry,moment?"variance":quantile?"median":operation->text);
            if(quantile&&(type==Type::Invalid||
               (inputType(1)!=Type::Integer&&inputType(1)!=Type::BigInteger&&inputType(1)!=Type::Rational))) {
                reject("Use tensor_quantile(T,p,axes) with a real precision tensor and an exact rational p.");
                return Type::Invalid;
            }
            if(moment&&(type==Type::Invalid||inputType(1)!=Type::Integer)) {
                reject("Precision tensor moments require dedicated precision entries and an integer order.");
                return Type::Invalid;
            }
            if(!moment&&!quantile&&(type==Type::Invalid||operation->kind!=ExprKind::StringLiteral)) {
                reject("Use a literal sum, mean, variance, sample_variance, min, max, range or median for this precision tensor.");
                return Type::Invalid;
            }
            const auto selected=axes(required-1,tensor->shape);
            Axes resultShape;
            if(selected&&!tensor->shape.empty()) {
                for(std::size_t d=0;d<tensor->shape.size();++d)
                    if(std::find(selected->begin(),selected->end(),d)==selected->end())
                        resultShape.push_back(tensor->shape[d]);
                if(resultShape.empty())resultShape.push_back(1);
            }
            value->schema=tensorSchema(type,std::move(resultShape));
            return valid?Type::Tensor:Type::Invalid;
        }
        if(name=="tensor_contract"||(name=="matmul"&&(inputType(0)==Type::Tensor||inputType(1)==Type::Tensor))) {
            const bool axisContract=name=="tensor_contract";
            const auto required=axisContract?4u:2u;
            arity(required,false);
            if(count!=required||inputType(0)!=Type::Tensor||inputType(1)!=Type::Tensor) {
                reject("Tensor contraction requires two dedicated precision tensors.");
                return Type::Invalid;
            }
            const auto& a=value->children[0]->schema;
            const auto& b=value->children[1]->schema;
            if(!a||!b||(!axisContract&&((!a->shape.empty()&&a->shape.size()!=2)||
                                       (!b->shape.empty()&&b->shape.size()!=2)))) {
                reject("Precision tensor matmul requires two rank-two precision tensors.");
                return Type::Invalid;
            }
            const auto kind=precisionContractionType(a->tensorEntryType,b->tensorEntryType);
            if(kind==Type::Invalid) {
                reject("Tensor contraction requires bigint, rational, mpreal or mpcomplex tensor entries.");
                return Type::Invalid;
            }
            const auto leftAxes=axisContract?axes(2,a->shape):std::optional<Axes>(Axes{1});
            const auto rightAxes=axisContract?axes(3,b->shape):std::optional<Axes>(Axes{0});
            std::vector<std::size_t> shape;
            if(leftAxes&&rightAxes&&!a->shape.empty()&&!b->shape.empty()) {
                if(leftAxes->size()!=rightAxes->size())reject("Tensor contraction axis counts must agree.");
                else for(std::size_t k=0;k<leftAxes->size();++k)
                    if(a->shape[(*leftAxes)[k]]!=b->shape[(*rightAxes)[k]])
                        reject("Tensor contraction extents must agree for every axis pair.");
                auto appendShape=[&](const auto& input,const Axes& skip){
                    for(std::size_t d=0;d<input.size();++d)
                        if(std::find(skip.begin(),skip.end(),d)==skip.end())shape.push_back(input[d]);
                };
                appendShape(a->shape,*leftAxes);
                appendShape(b->shape,*rightAxes);
                if(shape.empty())shape.push_back(1);
                if(shape.size()>8)reject("Tensor contraction result exceeds rank eight.");
            }
            value->schema=tensorSchema(kind,std::move(shape));
            return valid?Type::Tensor:Type::Invalid;
        }
        Type result=Type::RealMatrix;
        if(name=="matmul") {arity(2);array(0);array(1);result=promoted(inputType(0),inputType(1));}
        else if(name=="pde_discretize"||name=="pde_krylov_reduce") {
            const auto discretize=name=="pde_discretize";
            arity(3,!discretize);
            realArray(1,!discretize);
            auto schema=std::make_shared<ValueSchema>();
            const auto addField=[&](const char* key,Type type){schema->fields.push_back({key,type,{}});};
            if(discretize) {
                if(inputType(0)!=Type::Symbolic&&inputType(0)!=Type::Invalid)
                    reject("PDE discretization requires one declared real symbolic coordinate.");
                if(inputType(2)!=Type::Record&&inputType(2)!=Type::Invalid)
                    reject("PDE coefficient and boundary settings require a record.");
                for(const auto* key:{"coordinates","mass","grounding","conductance","load"})
                    addField(key,Type::RealMatrix);
                addField("format",Type::String);
            } else {
                record(0);
                if(inputType(2)!=Type::Integer&&inputType(2)!=Type::Invalid)
                    reject("Diffusion reduction needs an integer retained rank.");
                for(const auto* key:{"A","B","C","mass","stiffness","input","lift","project","storage_output"})
                    addField(key,Type::RealMatrix);
                for(const auto* key:{"rank","mean_preserved"})addField(key,Type::Integer);
                for(const auto* key:{"projection_error","shift_backward_error"})addField(key,Type::Real);
            }
            for(const auto* key:{"cells","native_operations"})addField(key,Type::Integer);
            addField("evidence",Type::String);
            value->schema=std::move(schema);result=Type::Record;
        }
        else if(name=="galerkin_reduce") {
            arity(4);
            for(std::size_t i=0;i<4;++i)realArray(i,true);
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"A","B","C","metric","lift","project","anchor","forcing","output_offset","state_scales"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            for(const auto* field:{"rank","constraint_count","native_operations","closed_subspace"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"constraint_error","projection_error","energy_identity_error","reduced_metric_rcond",
                                   "generator_residual","input_residual","forcing_residual"})
                schema->fields.push_back({field,Type::Real,{}});
            schema->fields.push_back({"verification",Type::String,{}});
            value->schema=std::move(schema);result=Type::Record;
        }
        else if(name=="balanced_truncation") {
            arity(4,false);realArray(0);realArray(1);realArray(2);
            if(inputType(3)!=Type::Integer&&inputType(3)!=Type::Invalid)reject("Balanced truncation requires an integer retained rank.");
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"A","B","C","lift","project","hankel_values"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            for(const auto* field:{"error_bound_estimate","biorthogonality_error","controllability_residual",
                 "observability_residual","full_spectral_abscissa","reduced_spectral_abscissa"})
                schema->fields.push_back({field,Type::Real,{}});
            schema->fields.push_back({"rank",Type::Integer,{}});
            schema->fields.push_back({"verification",Type::String,{}});
            value->schema=std::move(schema);result=Type::Record;
        }
        else if(name=="pod") {
            arity(2);realArray(0);
            if(inputType(1)!=Type::Integer&&inputType(1)!=Type::Invalid)reject("POD requires an integer retained rank.");
            auto schema=std::make_shared<ValueSchema>();
            for(const auto* field:{"basis","coordinates","reconstruction","mean","singular_values"})
                schema->fields.push_back({field,Type::RealMatrix,{}});
            for(const auto* field:{"rank","numerical_rank","centered","degenerate_cut","backend_threads"})
                schema->fields.push_back({field,Type::Integer,{}});
            for(const auto* field:{"retained_energy_fraction","discarded_frobenius","projection_error","reconstruction_error","relative_error","orthogonality_error"})
                schema->fields.push_back({field,Type::Real,{}});
            schema->fields.push_back({"verification",Type::String,{}});
            value->schema=std::move(schema);result=Type::Record;
        }
        else if(name=="batchmul") {
            arity(2);if(inputType(0)!=Type::Tuple||inputType(1)!=Type::Tuple)reject("batchmul requires equal tuples of 1..16 numeric matrices.");
            auto schema=std::make_shared<ValueSchema>();
            if(count>=2&&value->children[0]->schema&&value->children[1]->schema){const auto& a=value->children[0]->schema->elements;const auto& b=value->children[1]->schema->elements;
                if(a.empty()||a.size()>16||a.size()!=b.size())reject("batchmul tuple lengths must match and be in 1..16.");
                for(std::size_t i=0;i<std::min(a.size(),b.size());++i){if((!matrixType(a[i].type)&&!rangeType(a[i].type))||(!matrixType(b[i].type)&&!rangeType(b[i].type)))reject("Each batch entry must be a numeric matrix.");schema->elements.push_back({{},promoted(a[i].type,b[i].type),{}});}
            }
            value->schema=std::move(schema);result=Type::Tuple;
        }else if(name=="sparse") {
            if(count!=1&&count!=5)reject("Use sparse(A) or sparse(row_indices,column_indices,values,rows,columns).");
            Type entries=Type::RealMatrix;
            if(count==1){array(0);entries=promoted(inputType(0),Type::RealMatrix);}
            if(count==5){realArray(0);realArray(1);array(2);entries=promoted(inputType(2),Type::RealMatrix);for(std::size_t i=3;i<5;++i)if(inputType(i)!=Type::Integer&&inputType(i)!=Type::Invalid)reject("Sparse dimensions require Integer type.");}
            value->schema=sparseSchema(entries);result=Type::Record;
        }else if(sparseOperation) {
            const bool binary=name=="sparsemul"||name=="sparsesolve"||name=="sparse_solve_report";
            arity(binary?2:1,name!="full"&&name!="nnz");record(0);
            if(name=="nnz")result=Type::Integer;
            else if(name=="full")result=sparseElement(0);
            else if(name=="sparsetranspose"){value->schema=sparseSchema(sparseElement(0));result=Type::Record;}
            else if(name=="sparsemul"){
                if(inputType(1)==Type::Record){value->schema=sparseSchema(promoted(sparseElement(0),sparseElement(1)));result=Type::Record;}
                else {array(1);result=promoted(sparseElement(0),inputType(1));}
            }else {
                realArray(1);if(sparseElement(0)==Type::PentarnionMatrix)reject("Sparse equation solving uses real entries; construct an explicit real-coordinate left/right operator.");
                result=name=="sparse_solve_report"?Type::Record:Type::RealMatrix;
            }
        }else if(solve) {
            arity(2);array(0);array(1);
            if(name=="linsolve"||name=="solve_report"){realArray(0);realArray(1);result=name=="solve_report"?Type::Record:Type::RealMatrix;}
            else result=promoted(inputType(0),inputType(1));
        }else if(op){arity(1);array(0,true);result=Type::RealMatrix;}
        else {
            arity(1);realArray(0,name=="det");
            if(name=="det"||name=="rcond"||name=="cond")result=Type::Real;
            else if(name=="rank")result=Type::Integer;
            else if(name=="inv"||name=="chol")result=Type::RealMatrix;
            else {
                auto schema=std::make_shared<ValueSchema>();
                schema->fields={{"rank",Type::Integer,{}},{"rcond",Type::Real,{}},{"backend_threads",Type::Integer,{}}};
                auto matrixFields=[&](std::initializer_list<const char*> names){for(const auto field:names)schema->fields.push_back({field,Type::RealMatrix,{}});};
                if(name=="lu")matrixFields({"L","U","P"});
                else if(name=="qr")matrixFields({"Q","R","P"});
                else if(name=="svd")matrixFields({"U","S","V","singular_values"});
                else if(name=="eig")matrixFields({"vectors_real","vectors_imag","values_real","values_imag"});
                else matrixFields({"Q","T"});
                value->schema=std::move(schema);result=Type::Record;
            }
        }
        if(name=="solve_report"||name=="sparse_solve_report"){
            auto schema=std::make_shared<ValueSchema>();schema->fields={{"solution",Type::RealMatrix,{}},{"residual_norm",Type::Real,{}},{"relative_residual",Type::Real,{}},{"rank",Type::Integer,{}},{"rank_available",Type::Integer,{}},{"rcond",Type::Real,{}},{"rcond_available",Type::Integer,{}},{"iterations",Type::Integer,{}},{"error_estimate",Type::Real,{}},{"converged",Type::Integer,{}},{"backend_threads",Type::Integer,{}},{"method",Type::String,{}}};value->schema=std::move(schema);
        }
        return valid?result:Type::Invalid;
    }
