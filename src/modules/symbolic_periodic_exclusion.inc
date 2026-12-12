namespace periodic_exclusion {

Json certify(ScalarContext& context,const Json& request) {
    const auto names=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    const auto n=names.size();
    const auto mode=request.value("method",std::string("drift"));
    const auto bits=request.value("bits",128);
    const auto maxDepth=request.value("max_depth",10u);
    const auto maxBoxes=request.value("max_boxes",1024u);
    if(context.complex()||context.approximate()||!context.conditions().empty()||
       n<1||n>6||!entries.is_array()||entries.size()!=n||!lower.is_array()||lower.size()!=n||
       !upper.is_array()||upper.size()!=n||bits<64||bits>512||maxDepth>18||maxBoxes<1||maxBoxes>4096||
       (mode!="drift"&&(mode!="bendixson"||n!=2)))
        throw Error(1,"Use a bounded real vector field and a rational box. Bendixson certificates require a planar field.");

    auto ordered=names;
    std::sort(ordered.begin(),ordered.end());
    if(std::adjacent_find(ordered.begin(),ordered.end())!=ordered.end())
        throw Error(1,"Periodic exclusion needs distinct state symbols.");
    Box domain(n);
    std::vector<Expr> field;
    field.reserve(n);
    for(std::size_t i=0;i<n;++i) {
        readRational(context,lower.at(i),domain[i].lower.value);
        readRational(context,upper.at(i),domain[i].upper.value);
        if(fmpq_cmp(domain[i].lower.value,domain[i].upper.value)>=0)
            throw Error(1,"Each box dimension needs a lower bound strictly smaller than its upper bound.");
        if(!entries.at(i).is_string())throw Error(1,"Use canonical exact source for each vector-field component.");
        field.push_back(context.parse(entries.at(i).get_ref<const std::string&>()));
    }

    auto test=context.parse("0");
    if(mode=="drift") {
        if(!request.contains("weight"))throw Error(1,"Supply weights for the drift observable.");
        const auto& weight=request.at("weight");
        if(!weight.is_array()||weight.size()!=n)throw Error(1,"A drift certificate needs one rational weight per state.");
        bool nonzero=false;
        for(std::size_t i=0;i<n;++i) {
            Rational entry;
            readRational(context,weight.at(i),entry.value);
            nonzero=nonzero||fmpq_sgn(entry.value)!=0;
            test=context.add(test,context.mul(context.parse(nonlinear_flow::rationalSource(entry)),field[i]));
        }
        if(!nonzero)throw Error(1,"The drift observable must have at least one nonzero weight.");
    } else {
        const auto multiplier=context.parse(request.value("multiplier",std::string("1")));
        for(std::size_t i=0;i<n;++i)
            test=context.add(test,context.diff(context.mul(multiplier,field[i]),names[i]));
    }
    // Reject conditions on the source field even if differentiation or a
    // zero weight could have eliminated them from the scalar test.
    if(context.approximate()||!context.conditions().empty())
        throw Error(1,"The periodic-exclusion proof requires unconditional exact rational polynomials.");

    std::size_t symbols=4096;
    for(const auto& component:field)
        (void)IntervalExpression(expressionGraph(context,component),names,bits,symbols);
    const IntervalExpression evaluator(expressionGraph(context,test),names,bits,symbols);
    struct Panel { Box box; unsigned depth; };
    std::vector<Panel> pending{{domain,0}};
    unsigned attempted=0,classified=0,unresolved=0;
    bool bothSigns=false;
    int direction=0;
    Endpoint margin,cellMargin;
    Ball evaluation;
    while(!pending.empty()&&attempted<maxBoxes) {
        auto panel=std::move(pending.back());
        pending.pop_back();
        context.tick();
        ++attempted;
        const Enclosure region(panel.box,bits);
        const bool evaluated=evaluator.evaluate(context,region.box,evaluation.value,bits);
        const int sign=evaluated&&arb_is_positive(evaluation.value)?1:
                       evaluated&&arb_is_negative(evaluation.value)?-1:0;
        if(sign) {
            ++classified;
            if(direction&&sign!=direction) {bothSigns=true;break;}
            arb_abs(evaluation.value,evaluation.value);
            arb_get_lbound_arf(cellMargin.value,evaluation.value,bits);
            if(!direction||arf_cmp(cellMargin.value,margin.value)<0)arf_set(margin.value,cellMargin.value);
            direction=sign;
        } else if(panel.depth==maxDepth) {
            ++unresolved;
        } else {
            const auto axis=trapping_region::widestAxis(panel.box);
            if(axis==n)throw Error(4,"Subdividing a nondegenerate exact box produced no split axis.");
            Rational mid;
            midpoint(mid,panel.box[axis]);
            auto right=panel.box;
            fmpq_set(panel.box[axis].upper.value,mid.value);
            fmpq_set(right[axis].lower.value,mid.value);
            pending.push_back({std::move(right),panel.depth+1});
            pending.push_back({std::move(panel.box),panel.depth+1});
        }
    }

    const bool excluded=!bothSigns&&pending.empty()&&!unresolved&&direction!=0&&arf_sgn(margin.value)>0;
    auto report=base("certified_periodic_orbit_exclusion",excluded?"complete_for_requested_box":"partial");
    report["verification"]=excluded?"interval_certified":"unresolved";
    report["outcome"]=excluded?"excluded":bothSigns?"opposite_signs":
        pending.empty()?"unresolved_boxes":"box_budget_exhausted";
    report["orbit_excluded"]=static_cast<int>(excluded);
    report["sign"]=excluded?direction:0;
    report["boxes_attempted"]=attempted;
    report["classified_boxes"]=classified;
    report["unresolved_boxes"]=unresolved+pending.size();
    report["evidence"]=excluded?(mode=="drift"?"strict_drift_on_entire_box":"strict_dulac_divergence_on_entire_box"):
                               "no_periodic_exclusion_proof";
    report["proof_report"]=Json{{"method",mode},{"input",request},{"working_precision_bits",bits},
        {"uniform_sign",excluded?direction:0},{"strict_margin",excluded?dyadic(margin):Json()},
        {"tested_derivative",context.source(test)}}.dump();
    report["text"]=excluded?"No nonconstant periodic orbit is contained in the certified box.":
                             "The selected sign test did not exclude periodic orbits in the box.";
    return report;
}

} // namespace periodic_exclusion