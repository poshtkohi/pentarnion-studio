// Included after symbolic_certified_nonlinear_flow.inc in the FLINT adapter.
namespace trapping_region {

enum class PanelStatus { certified, subdivide, outward, tangent };

struct PanelAssessment {
    PanelStatus status;
    Json witness;
};

struct Guard {
    IntervalExpression expression;
    bool requireNonzero;
};

class Field {
public:
    Field(ScalarContext& context,const Json& entries,const std::vector<std::string>& variables,slong bits)
        : context_(context),bits_(bits) {
        std::size_t remaining=2048;
        const auto expression=[&](const Expr& source) {
            return IntervalExpression(expressionGraph(context_,source),variables,bits_,remaining);
        };
        for(const auto& source:entries) {
            if(!source.is_string())throw Error(1,"A trapping-region field needs exact rational symbolic source.");
            components_.push_back(expression(context_.parse(source.get_ref<const std::string&>())));
        }
        for(const auto& condition:context_.conditions()) {
            if(condition.relation!="nonzero"&&condition.relation!="positive"&&condition.relation!="nonnegative")
                throw Error(1,"A trapping-region field supports exact nonzero and strict source-domain guards.");
            guards_.push_back({expression(condition.expression),condition.relation=="nonzero"});
        }
        if(context_.approximate())throw Error(1,"A trapping-region field requires exact real rational coefficients.");
    }

    PanelAssessment assess(const Box& panel,std::size_t axis,bool upper,arf_t lower) const {
        Enclosure enclosure(panel,bits_);
        Ball value;
        if(axis==components_.size()) {
            if(!defined(enclosure.box))return {PanelStatus::subdivide,{}};
            for(const auto& entry:components_)
                if(!entry.evaluate(context_,enclosure.box,value.value,bits_)||!nonlinear_flow::bounded(value.value))
                    return {PanelStatus::subdivide,{}};
            return {PanelStatus::certified,{}};
        }
        // Domain checking is also performed on the whole rectangle. Here,
        // separate guard checks keep a local outward witness meaningful
        // even when the whole-box domain could not be covered.
        if(defined(enclosure.box)&&signedComponent(enclosure.box,axis,upper,value.value)&&arb_is_positive(value.value)) {
            arb_get_lbound_arf(lower,value.value,bits_);
            if(arf_sgn(lower)>0)return {PanelStatus::certified,{}};
        }
        if(!defined(enclosure.center)||!signedComponent(enclosure.center,axis,upper,value.value)||
           (!arb_is_negative(value.value)&&!arb_is_zero(value.value)))
            return {PanelStatus::subdivide,{}};
        auto point=Json::array();
        for(const auto& coordinate:enclosure.exactCenter)point.push_back(nonlinear_flow::rationalSource(coordinate));
        return {arb_is_negative(value.value)?PanelStatus::outward:PanelStatus::tangent,
                Json{{"point",std::move(point)},{"signed_speed",boundsSingle(value.value)}}};
    }

private:
    bool defined(const Balls& input) const {
        Ball value;
        for(const auto& guard:guards_) {
            if(!guard.expression.evaluate(context_,input,value.value,bits_))return false;
            // Strict positivity for a nonnegative guard guarantees that the
            // source remains regular on a neighborhood of the closed box.
            if(guard.requireNonzero?!arb_is_nonzero(value.value):!arb_is_positive(value.value))return false;
        }
        return true;
    }

    bool signedComponent(const Balls& input,std::size_t axis,bool upper,arb_t value) const {
        if(!components_[axis].evaluate(context_,input,value,bits_)||!nonlinear_flow::bounded(value))return false;
        if(upper)arb_neg(value,value);
        return true;
    }

    Json boundsSingle(const arb_t value) const {
        Endpoint lo,hi;
        arb_get_lbound_arf(lo.value,value,bits_);
        arb_get_ubound_arf(hi.value,value,bits_);
        return Json::array({dyadic(lo),dyadic(hi)});
    }

    ScalarContext& context_;
    slong bits_;
    std::vector<IntervalExpression> components_;
    std::vector<Guard> guards_;
};

std::size_t widestAxis(const Box& box) {
    Rational width,largest;
    auto axis=box.size();
    for(std::size_t i=0;i<box.size();++i) {
        fmpq_sub(width.value,box[i].upper.value,box[i].lower.value);
        if(fmpq_cmp(width.value,largest.value)>0) {
            fmpq_set(largest.value,width.value);
            axis=i;
        }
    }
    return axis;
}

Json cover(ScalarContext& context,const Field& field,const Box& start,std::size_t axis,bool upper,
           std::size_t& remaining,std::size_t maxDepth) {
    struct Panel { Box bounds; std::size_t depth; };
    std::vector<Panel> pending{{start,0}};
    std::size_t visited=0,certified=0,limited=0;
    // Finite exact rational depth-first subdivision. Only a cover with all
    // leaves verified is a proof. A shared visit budget applies to all calls.
    Endpoint margin,cellLower;
    bool hasMargin=false;
    const auto report=[&](std::string_view outcome) {
        Json result={{"status",outcome},{"visited",visited},{"certified_panels",certified}};
        if(hasMargin&&outcome=="certified")result["signed_lower_bound"]=dyadic(margin);
        return result;
    };
    while(!pending.empty()&&remaining>0) {
        context.tick();
        --remaining;
        ++visited;
        const auto panel=std::move(pending.back());
        pending.pop_back();
        arf_zero(cellLower.value);
        const auto assessment=field.assess(panel.bounds,axis,upper,cellLower.value);
        if(assessment.status==PanelStatus::certified) {
            ++certified;
            if(arf_sgn(cellLower.value)>0) {
                if(!hasMargin||arf_cmp(cellLower.value,margin.value)<0)
                    arf_set(margin.value,cellLower.value);
                hasMargin=true;
            }
            continue;
        }
        if(assessment.status==PanelStatus::outward||assessment.status==PanelStatus::tangent) {
            auto result=report(assessment.status==PanelStatus::outward?"outward":"tangent");
            result["witness"]=assessment.witness;
            return result;
        }
        const auto direction=widestAxis(panel.bounds);
        if(panel.depth==maxDepth||direction==panel.bounds.size()) {
            ++limited;
            continue;
        }
        Rational middle;
        midpoint(middle,panel.bounds[direction]);
        auto left=panel.bounds,right=panel.bounds;
        fmpq_set(left[direction].upper.value,middle.value);
        fmpq_set(right[direction].lower.value,middle.value);
        pending.push_back({std::move(right),panel.depth+1});
        pending.push_back({std::move(left),panel.depth+1});
    }
    if(!pending.empty())return report("cell_budget");
    return report(limited?"unresolved":"certified");
}

Json certify(ScalarContext& context,const Json& request) {
    const auto variables=request.at("variables").get<std::vector<std::string>>();
    const auto& entries=request.at("entries");
    const auto& lower=request.at("lower");
    const auto& upper=request.at("upper");
    const auto dimension=variables.size();
    const auto bits=request.value("bits",std::size_t{128});
    const auto maxCells=request.value("max_cells",std::size_t{512});
    const auto maxDepth=request.value("max_depth",std::size_t{16});
    if(context.approximate()||context.complex()||dimension<1||dimension>4||
       !entries.is_array()||entries.size()!=dimension||!lower.is_array()||lower.size()!=dimension||
       !upper.is_array()||upper.size()!=dimension||bits<32||bits>1024||maxCells<1||maxCells>4096||maxDepth>24)
        throw Error(1,"Use 1..4 exact real states, exact box bounds, 32..1024 bits, 1..4096 cells and maximum depth 0..24.");
    auto sorted=variables;
    std::sort(sorted.begin(),sorted.end());
    if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())
        throw Error(1,"Trapping-region state variables must be distinct.");
    for(const auto& variable:variables)(void)context.variable(variable);
    Box region(dimension);
    for(std::size_t i=0;i<dimension;++i) {
        readRational(context,lower.at(i),region[i].lower.value);
        readRational(context,upper.at(i),region[i].upper.value);
        if(fmpq_cmp(region[i].lower.value,region[i].upper.value)>=0)
            throw Error(1,"Each trapping-region lower bound must be strictly smaller than its upper bound.");
    }
    const auto precision=static_cast<slong>(bits);
    const Field field(context,entries,variables,precision);
    auto cells=maxCells;
    auto domain=cover(context,field,region,dimension,false,cells,maxDepth);
    const auto domainCertified=domain.at("status")=="certified";
    auto faces=Json::array();
    std::size_t inward=0,outward=0;
    for(std::size_t axis=0;axis<dimension;++axis)for(const bool upperFace:{false,true}) {
        auto face=region;
        if(upperFace)fmpq_set(face[axis].lower.value,face[axis].upper.value);
        else fmpq_set(face[axis].upper.value,face[axis].lower.value);
        auto proof=cover(context,field,face,axis,upperFace,cells,maxDepth);
        proof["state"]=variables[axis];
        proof["side"]=upperFace?"upper":"lower";
        if(proof.at("status")=="certified")++inward;
        if(proof.at("status")=="outward")++outward;
        faces.push_back(std::move(proof));
    }
    const auto proved=domainCertified&&inward==2*dimension;
    const auto refuted=domainCertified&&outward>0;
    auto result=base("rigorous_trapping_region",proved||refuted?"complete_for_declared_scope":"partial");
    result["execution"]=proved||refuted?"completed":"partial";
    result["verification"]=proved||refuted?"interval_certified":"unchecked";
    result["evidence"]=proved?"interval_certified":refuted?"interval_counterexample":"unchecked";
    result["outcome"]=proved?"strictly_inward":refuted?"outward_witness":domainCertified?"face_unresolved":"domain_unresolved";
    result["method"]="Arb inward normal intervals on a rational rectangular cover";
    result["domain_status"]=domain.at("status");
    result["domain_report"]=std::move(domain);
    result["face_report"]=faces.dump();
    result["faces"]=std::move(faces);
    result["certified_faces"]=inward;
    result["outward_faces"]=outward;
    result["state_count"]=dimension;
    result["visited_cells"]=maxCells-cells;
    result["working_precision_bits"]=bits;
    result["text"]=proved?"The vector field is strictly inward on every face. The box is forward invariant.":
        refuted?"A certified outward vector at a boundary point disproves forward invariance.":
        domainCertified?"At least one face lacks a strict inward certificate.":
        "The rational field was not certified to be regular over the whole box.";
    return result;
}

} // namespace trapping_region
