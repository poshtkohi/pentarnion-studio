// Included by symbolic_flint.cpp inside the exact FLINT adapter.

struct AcbMatrix {
    acb_mat_t value;
    explicit AcbMatrix(slong order) { acb_mat_init(value,order,order); }
    ~AcbMatrix() { acb_mat_clear(value); }
    AcbMatrix(const AcbMatrix&) = delete;
    AcbMatrix& operator=(const AcbMatrix&) = delete;
};

struct AcbVector {
    acb_ptr value;
    slong size;
    explicit AcbVector(slong count):value(_acb_vec_init(count)),size(count) {}
    ~AcbVector() { _acb_vec_clear(value,size); }
    AcbVector(const AcbVector&) = delete;
    AcbVector& operator=(const AcbVector&) = delete;
};

Json complexSpectrum(ScalarContext& context,const Json& request) {
    const auto rows=request.value("rows",std::size_t{});
    auto bits=request.value("bits",std::size_t{128});
    const auto maxBits=request.value("max_bits",std::min<std::size_t>(2048,4*bits));
    if(rows<1||rows>12||request.value("columns",std::size_t{})!=rows||
       bits<32||bits>2048||maxBits<bits||maxBits>2048||context.approximate()||context.complex())
        throw Error(1,"Complex spectrum requires a closed rational square matrix of order 1..12 and 32..2048 working bits.");
    const auto order=static_cast<slong>(rows);
    const auto read=[](ScalarContext& c,const Json& src) {
        if(!src.is_array())throw Error(1,"Complex spectrum matrices require exact rational entries.");
        std::vector<std::unique_ptr<Rational>> result;
        result.reserve(src.size());
        for(const auto& source:src) {
            auto entry=std::make_unique<Rational>();
            readRational(c,source,entry->value,8192);
            result.push_back(std::move(entry));
        }
        return result;
    };
    const auto& realInput=request.at("entries");
    const auto imagInput=request.value("imaginary",Json::array());
    if(realInput.size()!=rows*rows||(!imagInput.empty()&&imagInput.size()!=rows*rows))
        throw Error(1,"Complex spectrum requires matching real and imaginary square matrices.");
    const auto real=read(context,realInput);
    const auto imag=read(context,imagInput);
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"Complex spectrum requires closed exact rational entries with resolved domain conditions.");

    const auto vectorOption=request.find("vectors");
    if(vectorOption!=request.end()&&!vectorOption->is_boolean())
        throw Error(1,"Complex spectrum expects a Boolean vector request.");
    const bool vectorsRequested=request.value("vectors",false);
    AcbMatrix input(order),vectors(order);
    AcbMatrix left(vectorsRequested?order:0),right(vectorsRequested?order:0);
    AcbVector approximate(order),certified(order);
    bool resolved=false;
    bool vectorsCertified=false;
    bool retried=false;
    for(;;) {
        const auto precision=static_cast<slong>(bits);
        context.tick(rows*rows*(64+bits/4));
        for(slong i=0;i<order;++i) for(slong j=0;j<order;++j) {
            const auto index=static_cast<std::size_t>(i*order+j);
            auto target=acb_mat_entry(input.value,i,j);
            arb_set_fmpq(acb_realref(target),real[index]->value,precision);
            if(!imag.empty())arb_set_fmpq(acb_imagref(target),imag[index]->value,precision);
        }
        if(vectorsRequested)context.tick(rows*rows*rows*(16+bits/64));
        acb_mat_approx_eig_qr(approximate.value,nullptr,vectors.value,input.value,nullptr,0,precision);
        resolved=acb_mat_eig_simple(certified.value,vectorsRequested?left.value:nullptr,
                                   vectorsRequested?right.value:nullptr,input.value,approximate.value,
                                   vectors.value,precision)!=0;
        // ACB may certify the simple eigenvalues but fail to bound R's inverse.
        vectorsCertified=vectorsRequested&&resolved&&acb_mat_is_finite(left.value)&&acb_mat_is_finite(right.value);
        if((resolved&&(!vectorsRequested||vectorsCertified))||bits==maxBits)break;
        bits=std::min(maxBits,2*bits);
        retried=true;
    }
    bool clustered=false;
    if(!resolved) {
        context.tick(rows*rows*(64+bits/4));
        resolved=acb_mat_eig_multiple(certified.value,input.value,approximate.value,vectors.value,
                                     static_cast<slong>(bits))!=0;
        clustered=resolved;
    }

    auto result=base("rigorous_eigenvalue_enclosures","partial");
    result["method"]="FLINT ACB midpoint QR followed by eigenvalue enclosure certification";
    result["working_precision_bits"]=bits;
    result["precision_escalated"]=retried;
    result["matrix_order"]=rows;
    result["eigenvector_status"]=vectorsRequested?"unavailable":"not_requested";
    const auto inconclusive=[&] {
        result["outcome"]="inconclusive";
        result["evidence"]="unchecked";
        result["diagnostic"]="The spectrum could not be enclosed in separated rectangles at the available precision.";
        return result;
    };
    if(!resolved)return inconclusive();

    // Check that exporting outward-rounded endpoints preserves disjoint rectangles.
    struct Rectangle {
        Endpoint realLower,realUpper,imagLower,imagUpper;
        Rectangle(acb_srcptr value,slong precision) {
            arb_get_interval_arf(realLower.value,realUpper.value,acb_realref(value),precision);
            arb_get_interval_arf(imagLower.value,imagUpper.value,acb_imagref(value),precision);
        }
        void appendTo(ScalarContext& context,Json& entries) const {
            for(const auto bound:{realLower.value,realUpper.value,imagLower.value,imagUpper.value})
                entries.push_back(exactEndpoint(context,bound));
        }
    };
    std::vector<std::unique_ptr<Rectangle>> rectangles;
    auto entries=Json::array();
    const auto endpointBits=static_cast<slong>(bits+32);
    for(slong begin=0;begin<order;) {
        slong end=begin+1;
        while(end<order&&acb_equal(certified.value+begin,certified.value+end))++end;
        const auto* eigenvalue=certified.value+begin;
        if(!acb_is_finite(eigenvalue))return inconclusive();
        auto rectangle=std::make_unique<Rectangle>(eigenvalue,endpointBits);
        for(const auto& previous:rectangles) {
            const bool disjoint=arf_cmp(rectangle->realUpper.value,previous->realLower.value)<0||
                arf_cmp(previous->realUpper.value,rectangle->realLower.value)<0||
                arf_cmp(rectangle->imagUpper.value,previous->imagLower.value)<0||
                arf_cmp(previous->imagUpper.value,rectangle->imagLower.value)<0;
            if(!disjoint)return inconclusive();
        }
        rectangle->appendTo(context,entries);
        entries.push_back(std::to_string(end-begin));
        rectangles.push_back(std::move(rectangle));
        begin=end;
    }
    context.tick(rows*rows*(32+bits/8));
    result["execution"]="completed";
    result["coverage"]="complete_for_declared_scope";
    result["verification"]="interval_certified";
    result["evidence"]="interval_certified";
    result["outcome"]=clustered?"enclosed_clusters":"enclosed_distinct";
    result["cluster_count"]=rectangles.size();
    result["rows"]=rectangles.size();
    result["columns"]=5;
    result["entries"]=std::move(entries);
    result["text"]="Certified complex eigenvalue rectangles. Columns give real bounds, imaginary bounds and eigenvalue count.";
    if(vectorsCertified&&!clustered) {
        context.tick(rows*rows*(32+bits/8));
        const auto exportMatrix=[&](const acb_mat_t matrix) {
            auto bounds=Json::array();
            for(slong i=0;i<order;++i)
                for(slong j=0;j<order;++j)
                    Rectangle(acb_mat_entry(matrix,i,j),endpointBits).appendTo(context,bounds);
            return Json{{"rows",rows*rows},{"columns",4},{"entries",std::move(bounds)}};
        };
        result["left_eigenvectors"]=exportMatrix(left.value);
        result["right_eigenvectors"]=exportMatrix(right.value);
        result["eigenvector_status"]="certified";
        result["text"]="Certified complex eigenvalue rectangles and biorthogonal left and right eigenvector bounds.";
    }
    return result;
}
