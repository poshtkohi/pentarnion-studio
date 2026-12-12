    Value precisionTensorMatmul(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=2||!std::holds_alternative<TensorValue>(arguments[0])||
           !std::holds_alternative<TensorValue>(arguments[1]))
            fail("R2550","Use matmul(A,B) with two rank-two precision tensors.",span);
        const auto& a=*std::get<TensorValue>(arguments[0]);
        const auto& b=*std::get<TensorValue>(arguments[1]);
        if(a.shape.size()!=2||b.shape.size()!=2)
            fail("R2550","Precision tensor matmul requires rank-two tensors.",span);
        return precisionTensorContraction(a,b,{1},{0},span);
    }

    std::vector<std::size_t> precisionTensorAxes(const Value& value,std::size_t rank,SourceSpan span) {
        const auto raw=numericVector(value,span,false);
        std::vector<std::size_t> selected;
        for(const auto index:raw) {
            if(index<1||index>static_cast<double>(rank)||std::floor(index)!=index)
                fail("R2550","Each axis must be a one-based integer within its tensor rank.",span);
            const auto axis=static_cast<std::size_t>(index-1);
            if(std::find(selected.begin(),selected.end(),axis)!=selected.end())
                fail("R2550","Axis vectors must not repeat an axis.",span);
            selected.push_back(axis);
        }
        return selected;
    }

    Value precisionTensorAxisContract(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=4||!std::holds_alternative<TensorValue>(arguments[0])||
           !std::holds_alternative<TensorValue>(arguments[1]))
            fail("R2550","Use tensor_contract(A,B,left_axes,right_axes) with dedicated precision tensors.",span);
        const auto& a=*std::get<TensorValue>(arguments[0]);
        const auto& b=*std::get<TensorValue>(arguments[1]);
        return precisionTensorContraction(a,b,precisionTensorAxes(arguments[2],a.shape.size(),span),
                                          precisionTensorAxes(arguments[3],b.shape.size(),span),span);
    }

    Value precisionTensorAxisReduction(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=3||!std::holds_alternative<TensorValue>(arguments[0])||
           !std::holds_alternative<std::string>(arguments[1]))
            fail("R2550","Use tensor_reduce(T,operation,axes) with a dedicated precision tensor.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto& operation=std::get<std::string>(arguments[1]);
        const auto type=language::precisionReductionType(tensor.entryType,operation);
        if(type==Type::Invalid)
            fail("R2550","This precision tensor does not support the requested reduction.",span);
        auto axes=precisionTensorAxes(arguments[2],tensor.shape.size(),span);
        // Preserve the tensor's source order within each reduction, regardless of selector order.
        std::sort(axes.begin(),axes.end());
        if(operation=="variance"||operation=="sample_variance")
            return precisionTensorCenteredReduction(tensor,axes,type,operation=="sample_variance",2,span);
        if(operation!="sum"&&operation!="mean")
            return precisionTensorOrderReduction(tensor,axes,type,operation=="median"?"quantile":operation,"1/2",span);
        std::vector<std::size_t> unitShape,unitAxes;
        for(const auto axis:axes) {
            unitAxes.push_back(unitShape.size());
            unitShape.push_back(tensor.shape[axis]);
        }
        const auto units=std::get<TensorValue>(constructPrecisionTensor(I(1),Type::BigInteger,std::move(unitShape),span));
        return precisionTensorContraction(tensor,*units,axes,unitAxes,span,operation=="mean");
    }

    Value precisionTensorWeightedReduction(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=4||!std::holds_alternative<TensorValue>(arguments[0])||
           !std::holds_alternative<TensorValue>(arguments[1])||!std::holds_alternative<std::string>(arguments[2]))
            fail("R2550","Use tensor_weighted_reduce(T,W,operation,axes) with precision values and exact real weights.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto& weights=*std::get<TensorValue>(arguments[1]);
        const auto& operation=std::get<std::string>(arguments[2]);
        const auto type=language::precisionReductionType(tensor.entryType,operation);
        if(type==Type::Invalid||(operation!="mean"&&operation!="variance")||weights.shape.size()!=1||
           (weights.entryType!=Type::BigInteger&&weights.entryType!=Type::Rational))
            fail("R2550","Weighted tensor reductions need rank-one exact real weights and mean or variance.",span);
        auto axes=precisionTensorAxes(arguments[3],tensor.shape.size(),span);
        std::sort(axes.begin(),axes.end());
        std::size_t extent=1;
        for(const auto axis:axes)extent*=tensor.shape[axis];
        if(weights.elements()!=extent)
            fail("R2550","The weight vector length must match the product of selected axis extents.",span);
        auto shape=precisionTensorFreeShape(tensor,axes);
        if(shape.empty())shape.push_back(1);
        const auto groups=checkedTensorCount(shape,1,span);
        SymbolicData data;
        data.complex=language::complexPrecisionType(tensor.entryType);
        WorkflowPrecision policy;
        data.entries=packPrecisionTensor(tensor,axes,extent,true,data,policy,span);
        const auto coefficients=packPrecisionTensor(weights,{0},extent,false,data,policy,span);
        auto request=workflowRequest(data,operation=="mean"?"precision_tensor_matmul":"precision_tensor_variance");
        request.update(SymbolicJson{{"weights",coefficients},{"rows",groups},{"inner",extent},
                                    {"digits",policy.digits},{"rounding",policy.rounding}});
        if(operation=="mean")request["columns"]=1;
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,type,std::move(shape),groups,policy,span);
    }

    Value precisionTensorAxisQuantile(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=3||!std::holds_alternative<TensorValue>(arguments[0]))
            fail("R2550","Use tensor_quantile(T,p,axes) with a real precision tensor.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto type=language::precisionReductionType(tensor.entryType,"median");
        const auto probabilityType=valueType(arguments[1]);
        if(type==Type::Invalid||(probabilityType!=Type::Integer&&probabilityType!=Type::Rational&&
                                probabilityType!=Type::BigInteger))
            fail("R2550","A tensor quantile needs real precision entries and an exact rational probability.",span);
        auto axes=precisionTensorAxes(arguments[2],tensor.shape.size(),span);
        std::sort(axes.begin(),axes.end());
        return precisionTensorOrderReduction(tensor,axes,type,"quantile",
            workflowLiftValue(arguments[1],span).entries.front(),span);
    }

    Value precisionTensorAxisMoment(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=3||!std::holds_alternative<TensorValue>(arguments[0]))
            fail("R2550","Use tensor_moment(T,order,axes) with a dedicated precision tensor.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto type=language::precisionReductionType(tensor.entryType,"variance");
        const auto order=integer(arguments[1],span);
        if(type==Type::Invalid||order<2||order>8||(language::complexPrecisionType(tensor.entryType)&&order%2!=0))
            fail("R2550","Use central-moment order 2..8 for real entries or an even radial order for complex entries.",span);
        auto axes=precisionTensorAxes(arguments[2],tensor.shape.size(),span);
        std::sort(axes.begin(),axes.end());
        return precisionTensorCenteredReduction(tensor,axes,type,false,static_cast<unsigned>(order),span);
    }

    std::vector<std::size_t> precisionTensorFreeShape(const TensorData& tensor,
                                                      const std::vector<std::size_t>& axes) {
        std::vector<std::size_t> shape;
        for(std::size_t d=0;d<tensor.shape.size();++d)
            if(std::find(axes.begin(),axes.end(),d)==axes.end())shape.push_back(tensor.shape[d]);
        return shape;
    }

    std::vector<std::string> packPrecisionTensor(const TensorData& operand,
        const std::vector<std::size_t>& axes,std::size_t inner,bool left,
        SymbolicData& data,WorkflowPrecision& policy,SourceSpan span) {
        std::vector<std::size_t> strides(operand.shape.size(),1);
        for(std::size_t d=1;d<strides.size();++d)
            strides[d]=strides[d-1]*operand.shape[d-1];
        std::vector<std::size_t> contractionStrides(operand.shape.size());
        std::size_t stride=1;
        for(const auto d:axes) {
            contractionStrides[d]=stride;
            stride*=operand.shape[d];
        }
        const auto freeCount=operand.elements()/inner;
        std::vector<std::string> source(operand.elements());
        for(std::size_t cell=0;cell<operand.precisionValues.size();++cell) {
            tick(span);
            std::size_t freeIndex=0,freeStride=1,k=0;
            for(std::size_t d=0;d<operand.shape.size();++d) {
                const auto index=cell/strides[d]%operand.shape[d];
                if(contractionStrides[d])k+=index*contractionStrides[d];
                else {
                    freeIndex+=index*freeStride;
                    freeStride*=operand.shape[d];
                }
            }
            const auto& entry=operand.precisionValues[cell];
            workflowMerge(data,*entry);
            workflowInheritPrecision(policy,*entry);
            source[left?freeIndex+freeCount*k:k+inner*freeIndex]=entry->entries.front();
        }
        return source;
    }

    Value precisionTensorOrderReduction(const TensorData& tensor,const std::vector<std::size_t>& axes,
                                         Type type,std::string_view operation,std::string probability,SourceSpan span) {
        auto shape=precisionTensorFreeShape(tensor,axes);
        if(shape.empty())shape.push_back(1);
        const auto groups=checkedTensorCount(shape,1,span),inner=tensor.elements()/groups;
        SymbolicData data;
        WorkflowPrecision policy;
        data.entries=packPrecisionTensor(tensor,axes,inner,true,data,policy,span);
        if(language::pointScalarType(type)&&!policy.digits)
            fail("R2550","Point tensor order statistics require a working precision.",span);
        auto request=workflowRequest(data,"precision_tensor_order");
        request.update(SymbolicJson{{"rows",groups},{"inner",inner},{"digits",policy.digits},
            {"rounding",policy.rounding},{"statistic",operation},{"probability",std::move(probability)}});
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,type,std::move(shape),groups,policy,span);
    }

    Value precisionTensorCenteredReduction(const TensorData& tensor,const std::vector<std::size_t>& axes,
                                             Type type,bool sample,unsigned order,SourceSpan span) {
        auto shape=precisionTensorFreeShape(tensor,axes);
        if(shape.empty())shape.push_back(1);
        const auto groups=checkedTensorCount(shape,1,span),inner=tensor.elements()/groups;
        if(sample&&inner<2)fail("R2550","Sample variance requires at least two entries per group.",span);
        SymbolicData data;
        data.complex=language::complexPrecisionType(tensor.entryType);
        WorkflowPrecision policy;
        data.entries=packPrecisionTensor(tensor,axes,inner,true,data,policy,span);
        if(language::pointScalarType(type)&&!policy.digits)
            fail("R2550","Point precision tensor moments require a working precision.",span);
        auto request=workflowRequest(data,order==2?"precision_tensor_variance":"precision_tensor_moment");
        if(order!=2)request["order"]=order;
        request["rows"]=groups;
        request["inner"]=inner;
        request["sample"]=sample;
        request["digits"]=policy.digits;
        request["rounding"]=policy.rounding;
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,type,std::move(shape),groups,policy,span);
    }

    Value precisionTensorSymmetry(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.size()!=3||!std::holds_alternative<TensorValue>(arguments[0])||
           !std::holds_alternative<std::string>(arguments[2]))
            fail("R2550","Use tensor_symmetry(T,[a,b],mode) with a dedicated precision tensor and a string mode.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto entry=tensor.entryType;
        if(!language::precisionScalarType(entry))
            fail("R2550","Tensor symmetry requires bigint, rational, mpreal or mpcomplex entries.",span);
        const auto axes=precisionTensorAxes(arguments[1],tensor.shape.size(),span);
        if(axes.size()!=2||tensor.shape[axes[0]]!=tensor.shape[axes[1]])
            fail("R2550","Tensor symmetry requires two distinct axes with equal extents.",span);
        const auto& mode=std::get<std::string>(arguments[2]);
        if(mode!="symmetric"&&mode!="alternating")
            fail("R2550","Use symmetric or alternating as the tensor symmetry mode.",span);
        SymbolicData data;
        data.complex=language::complexPrecisionType(entry);
        WorkflowPrecision policy;
        data.entries.reserve(tensor.precisionValues.size());
        for(const auto& cell:tensor.precisionValues) {
            tick(span);
            workflowMerge(data,*cell);
            workflowInheritPrecision(policy,*cell);
            data.entries.push_back(cell->entries.front());
        }
        if(language::pointScalarType(entry)&&!policy.digits)
            fail("R2550","Point precision tensor symmetry requires a working precision.",span);
        auto request=workflowRequest(data,"precision_tensor_symmetry");
        request.update(SymbolicJson{{"shape",tensor.shape},{"first_axis",axes[0]},
            {"second_axis",axes[1]},{"alternating",mode=="alternating"},
            {"digits",policy.digits},{"rounding",policy.rounding}});
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,entry==Type::BigInteger?Type::Rational:entry,
            tensor.shape,tensor.elements(),policy,span);
    }

    Value precisionTensorCovariance(const std::vector<Value>& arguments,SourceSpan span) {
        if(arguments.empty()||arguments.size()>2||!std::holds_alternative<TensorValue>(arguments[0]))
            fail("R2550","Use tensor_covariance(T[,mode]) with a rank-two precision tensor.",span);
        const auto& tensor=*std::get<TensorValue>(arguments[0]);
        const auto entry=tensor.entryType;
        if(tensor.shape.size()!=2||!language::precisionScalarType(entry))
            fail("R2550","Covariance requires a rank-two dedicated precision tensor.",span);
        bool sample=true;
        if(arguments.size()==2) {
            const auto* mode=std::get_if<std::string>(&arguments[1]);
            if(!mode||(*mode!="sample"&&*mode!="population"))
                fail("R2550","Covariance mode is sample or population.",span);
            sample=*mode=="sample";
        }
        const auto observations=tensor.shape[0],variables=tensor.shape[1];
        if(sample&&observations<2)fail("R2550","Sample covariance requires at least two observations.",span);
        if(variables>32||observations*variables*(variables+1)/2>65536)
            fail("R1005","Precision covariance exceeds its variable or work limit.",span);
        std::vector<std::size_t> shape{variables,variables};
        const auto count=checkedTensorCount(shape,1,span);
        SymbolicData data;
        data.complex=language::complexPrecisionType(entry);
        WorkflowPrecision policy;
        data.entries=packPrecisionTensor(tensor,{0},observations,false,data,policy,span);
        if(language::pointScalarType(entry)&&!policy.digits)
            fail("R2550","Point precision tensor covariance requires a working precision.",span);
        auto request=workflowRequest(data,"precision_tensor_covariance");
        request.update(SymbolicJson{{"observations",observations},{"variables",variables},
            {"digits",policy.digits},{"rounding",policy.rounding},{"sample",sample}});
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,entry==Type::BigInteger?Type::Rational:entry,
            std::move(shape),count,policy,span);
    }

    Value precisionTensorContraction(const TensorData& a,const TensorData& b,
                                     const std::vector<std::size_t>& leftAxes,
                                     const std::vector<std::size_t>& rightAxes,SourceSpan span,
                                     bool divideByInner=false) {
        auto type=language::precisionContractionType(a.entryType,b.entryType);
        if(divideByInner&&type==Type::BigInteger)type=Type::Rational;
        if(type==Type::Invalid||leftAxes.size()!=rightAxes.size())
            fail("R2550","Tensor contraction requires dedicated precision entries and matching axis counts.",span);
        std::size_t inner=1;
        for(std::size_t k=0;k<leftAxes.size();++k) {
            const auto extent=a.shape[leftAxes[k]];
            if(extent!=b.shape[rightAxes[k]])
                fail("R2550","Each pair of contracted tensor axes must have equal extents.",span);
            inner*=extent;
        }
        auto shape=precisionTensorFreeShape(a,leftAxes);
        const auto rightShape=precisionTensorFreeShape(b,rightAxes);
        shape.insert(shape.end(),rightShape.begin(),rightShape.end());
        if(shape.empty())shape.push_back(1);
        const auto rows=a.elements()/inner,columns=b.elements()/inner;
        const auto count=checkedTensorCount(shape,1,span);
        if(count>4096||count*inner>65536)
            fail("R1005","Precision tensor contraction exceeds its retained entry or arithmetic-work bound.",span);
        SymbolicData requestData;
        requestData.complex=language::complexPrecisionType(type);
        WorkflowPrecision policy;
        requestData.entries=packPrecisionTensor(a,leftAxes,inner,true,requestData,policy,span);
        auto right=packPrecisionTensor(b,rightAxes,inner,false,requestData,policy,span);
        if(language::pointScalarType(type)&&!policy.digits)
            fail("R2550","Point precision tensor contraction requires a working precision.",span);
        auto request=workflowRequest(requestData,"precision_tensor_matmul");
        request["right"]=std::move(right);
        request["rows"]=rows;
        request["inner"]=inner;
        request["columns"]=columns;
        request["digits"]=policy.digits;
        request["rounding"]=policy.rounding;
        request["integral"]=type==Type::BigInteger;
        if(divideByInner)request["divide_by_inner"]=true;
        const auto response=workflowInvoke(std::move(request),span,8000000);
        return precisionTensorBackendResult(response,type,std::move(shape),count,policy,span);
    }

    Value precisionTensorBackendResult(const SymbolicJson& response,Type type,std::vector<std::size_t> shape,
                                       std::size_t count,const WorkflowPrecision& policy,SourceSpan span) {
        const auto& entries=response.at("entries");
        if(!entries.is_array()||entries.size()!=count)
            fail("R2550","The precision tensor backend returned an invalid output shape.",span);
        std::vector<SymbolicValue> cells;
        cells.reserve(count);
        for(const auto& entry:entries) {
            SymbolicData cell;
            cell.type=type;
            cell.complex=language::complexPrecisionType(type);
            cell.entries={entry.get<std::string>()};
            if(policy.digits)
                workflowSetPointPolicy(cell,policy.digits,policy.rounding,cell.complex?"mpc":"mpfr");
            cells.push_back(workflowStore(std::move(cell),span,false));
        }
        return precisionTensorValue(type,std::move(shape),std::move(cells),span);
    }
