// Exact tensor arithmetic inside one declared algebraic number field.
namespace algebraic_tensor {

using Shape=std::vector<std::size_t>;

Shape positiveIndices(ScalarContext& context,const Json& raw,const char* diagnostic) {
    if(!raw.is_array()||raw.empty()||raw.size()>8)throw Error(1,diagnostic);
    Shape result;
    for(const auto& entry:raw) {
        const auto value=rational(context,entry);
        if(value<1||value>maximumEntries||denominator(value)!=1)throw Error(1,diagnostic);
        result.push_back(value.convert_to<std::size_t>());
    }
    return result;
}

struct Layout {
    Shape extents;
    Shape strides;
    std::size_t count=1;

    explicit Layout(Shape dimensions):extents(std::move(dimensions)) {
        for(const auto n:extents) {
            if(n>maximumEntries/count)
                throw Error(7,"An exact algebraic tensor may contain at most 256 elements.");
            strides.push_back(count);
            count*=n;
        }
    }

    Shape axes(ScalarContext& context,const Json& raw) const {
        auto selected=positiveIndices(context,raw,"Supply one to eight distinct one-based tensor axes.");
        std::array<bool,8> seen{};
        for(auto& axis:selected) {
            --axis;
            if(axis>=extents.size()||seen[axis])
                throw Error(1,"Algebraic tensor axes must be distinct and in range.");
            seen[axis]=true;
        }
        return selected;
    }

    Shape freeAxes(const Shape& selected) const {
        Shape result;
        for(std::size_t i=0;i<extents.size();++i)
            if(std::ranges::find(selected,i)==selected.end())result.push_back(i);
        return result;
    }

    Shape select(const Shape& selected) const {
        Shape result;
        for(const auto i:selected)result.push_back(extents[i]);
        return result;
    }

    Shape offsets(const Shape& order) const {
        Shape result{0};
        for(const auto axis:order) {
            const auto previousSize=result.size();
            for(std::size_t coordinate=1;coordinate<extents[axis];++coordinate)
                for(std::size_t j=0;j<previousSize;++j)
                    result.push_back(result[j]+coordinate*strides[axis]);
        }
        return result;
    }
};

struct Result {
    Shape shape;
    std::vector<Number> values;
    std::size_t groupSize=1;
};

Result contract(ScalarContext& context,Field& field,const Layout& lhs,
                const std::vector<Number>& left,const Json& request) {
    if(!request.contains("right")||!request.contains("right_shape")||
       !request.contains("axes")||!request.contains("right_axes"))
        throw Error(1,"Algebraic tensor contraction needs right, right_shape, axes and right_axes.");
    const Layout rhs(positiveIndices(context,request.at("right_shape"),"Supply a valid right tensor shape."));
    const auto right=readEntries(context,field,request.at("right"));
    if(right.size()!=rhs.count)throw Error(1,"The right tensor column does not match its shape.");
    const auto leftAxes=lhs.axes(context,request.at("axes"));
    const auto rightAxes=rhs.axes(context,request.at("right_axes"));
    if(lhs.select(leftAxes)!=rhs.select(rightAxes))
        throw Error(1,"Paired algebraic tensor contraction axes need matching extents.");
    const auto leftFree=lhs.freeAxes(leftAxes),rightFree=rhs.freeAxes(rightAxes);
    auto resultShape=lhs.select(leftFree);
    const auto rightShape=rhs.select(rightFree);
    resultShape.insert(resultShape.end(),rightShape.begin(),rightShape.end());
    if(resultShape.empty())resultShape.push_back(1);
    if(resultShape.size()>8)throw Error(7,"The contracted algebraic tensor exceeds eight axes.");
    const Layout output(std::move(resultShape));
    const auto leftBases=lhs.offsets(leftFree),rightBases=rhs.offsets(rightFree);
    const auto leftTerms=lhs.offsets(leftAxes),rightTerms=rhs.offsets(rightAxes);
    if(output.count*leftTerms.size()>8192)
        throw Error(7,"Algebraic tensor contraction exceeds 8192 coefficient-field products.");

    Result result{output.extents,{},leftTerms.size()};
    result.values.reserve(output.count);
    // With the left free axes first, varying the left offset fastest produces
    // a column-major result even when either contracted axis list is permuted.
    for(const auto rightBase:rightBases)
        for(const auto leftBase:leftBases) {
            Number sum;
            for(std::size_t k=0;k<leftTerms.size();++k) {
                context.tick();
                sum=field.add(sum,field.multiply(left[leftBase+leftTerms[k]],right[rightBase+rightTerms[k]]));
            }
            result.values.push_back(std::move(sum));
        }
    return result;
}

Result reduce(ScalarContext& context,Field& field,const Layout& layout,
              const std::vector<Number>& values,std::string_view mode,const Json& request) {
    const bool sample=mode=="sample_variance",variance=sample||mode=="variance";
    if(mode!="sum"&&mode!="mean"&&!variance)
        throw Error(1,"Choose contract, sum, mean, variance or sample_variance.");
    if(request.contains("right")||request.contains("right_shape")||request.contains("right_axes")||!request.contains("axes"))
        throw Error(1,"Algebraic tensor reductions take one input and one axes vector.");
    if(variance&&!request.contains("lower"))
        throw Error(1,"Algebraic tensor variance needs a selected real embedding.");
    const auto axes=layout.axes(context,request.at("axes"));
    const auto free=layout.freeAxes(axes);
    const auto terms=layout.offsets(axes);
    if(sample&&terms.size()<2)throw Error(1,"Sample variance needs at least two elements per group.");
    const auto count=terms.size();
    const Number divisor{Polynomial{Rational(1)/count}};
    const Number varianceDivisor{Polynomial{Rational(1)/(count-(sample?1:0))}};
    Result result{layout.select(free),{},count};
    if(result.shape.empty())result.shape.push_back(1);
    for(const auto start:layout.offsets(free)) {
        Number sum;
        for(const auto k:terms) {
            context.tick();
            sum=field.add(sum,values[start+k]);
        }
        if(mode=="sum")result.values.push_back(std::move(sum));
        else {
            auto mean=field.multiply(divisor,sum);
            if(!variance)result.values.push_back(std::move(mean));
            else {
                Number centered,raw;
                for(const auto k:terms) {
                    context.tick();
                    const auto& x=values[start+k];
                    const auto delta=field.add(x,field.negate(mean));
                    centered=field.add(centered,field.multiply(delta,delta));
                    raw=field.add(raw,field.multiply(x,x));
                }
                const auto rawIdentity=field.add(raw,field.negate(field.multiply(sum,mean)));
                if(centered!=rawIdentity)
                    throw Error(4,"An exact algebraic variance failed its raw-moment identity.");
                result.values.push_back(field.multiply(centered,varianceDivisor));
            }
        }
    }
    return result;
}

Json execute(ScalarContext& context,Field& field,const Json& request,
             const std::vector<Number>& values) {
    if(!request.contains("shape")||!request.contains("mode")||!request.at("mode").is_string())
        throw Error(1,"Supply shape and mode for exact algebraic tensor arithmetic.");
    const Layout layout(positiveIndices(context,request.at("shape"),"Supply a valid tensor shape."));
    if(values.size()!=layout.count)throw Error(1,"The algebraic tensor column does not match its shape.");
    const auto& mode=request.at("mode").get_ref<const std::string&>();
    const auto result=mode=="contract"?contract(context,field,layout,values,request):
        reduce(context,field,layout,values,mode,request);

    if(result.values.size()*field.degree()>4096)
        throw Error(7,"An algebraic tensor coefficient table exceeds 4096 entries.");
    auto report=field.metadata();
    report["verified_input_conditions"]=field.verifiedConditions();
    auto entries=Json::array(),coefficients=Json::array(),dimensions=Json::array();
    std::size_t coefficientBytes=0;
    for(const auto& value:result.values) {
        auto source=field.source(value);
        if(field.read(expressionGraph(context,context.parse(source)))!=value)
            throw Error(4,"An algebraic tensor output failed exact source reconstruction.");
        entries.push_back(std::move(source));
        appendCoefficientRow(context,coefficients,value.coefficients,field.degree(),coefficientBytes);
    }
    for(const auto extent:result.shape)dimensions.push_back(std::to_string(extent));
    report["mode"]=mode;
    report["group_size"]=result.groupSize;
    report["entries"]=std::move(entries);
    report["rows"]=result.values.size();
    report["columns"]=1;
    report["tensor_shape"]={{"entries",std::move(dimensions)},{"rows",result.shape.size()},{"columns",1}};
    report["coefficients"]={{"entries",std::move(coefficients)},{"rows",result.values.size()},{"columns",field.degree()}};
    report["representation"]="exact_algebraic_tensor";
    report["tensor_order"]="column_major";
    return report;
}

} // namespace algebraic_tensor
