namespace variational_jets {
#include "symbolic_holonomic_variations.inc"
#include "symbolic_rational_variations.inc"

Json compute(Ring& ring,const Json& request) {
    const auto rows=request.at("jet_rows").get<std::size_t>();
    const auto columns=request.at("jet_columns").get<std::size_t>();
    const auto& input=request.at("entries");
    if((columns!=3&&columns!=5&&columns!=7)||!rows||rows>maxVariables/columns||rows*columns>ring.ids.size()||
       !input.is_array()||input.size()!=1)
        throw Error(1,"Variational jets require one Lagrangian and three, five or seven derivative-order columns.");
    const auto jetCount=rows*columns,order=(columns-1)/2;
    const auto hasTime=request.value("has_time",false);
    if(hasTime&&jetCount==ring.ids.size())
        throw Error(1,"The explicit time symbol must follow the independent jet coordinates.");
    const auto rationalAction=request.value("rational_action",0);
    if(rationalAction!=0&&rationalAction!=1)throw Error(1,"Use rational_action=0 or 1.");
    if(rationalAction)return rationalVariationalJets(ring,request,rows,columns,hasTime);
    differential_operator::requireExact(ring);
    const auto lagrangian=ring.polynomial(input.front());
    differential_operator::requireExact(ring);
    for(const auto& [powers,coefficient]:lagrangian) {
        (void)coefficient;
        for(std::size_t row=0;row<rows;++row)
            for(std::size_t k=order+1;k<columns;++k)
                if(powers[row*columns+k])
                    throw Error(1,"The Lagrangian uses a jet above its declared derivative order.");
    }
    const auto derivative=[&](const Polynomial& polynomial) {
        auto sum=hasTime?ring.derivative(polynomial,jetCount):ring.zero();
        for(std::size_t row=0;row<rows;++row) {
            const auto base=row*columns;
            for(std::size_t k=0;k+1<columns;++k) {
                Monomial next{};
                next[base+k+1]=1;
                ring.addScaled(sum,ring.derivative(polynomial,base+k),next,1);
            }
            if(!ring.derivative(polynomial,base+columns-1).empty())
                throw Error(4,"Total differentiation exceeded the supplied variational jet layout.");
        }
        return sum;
    };

    std::vector<Polynomial> equations, momenta(rows*order,ring.zero()), hessian;
    auto energy=ring.zero();
    ring.addScaled(energy,lagrangian,{},-1);
    for(std::size_t row=0;row<rows;++row) {
        const auto jet=row*columns; const auto momentum=row*order;
        const auto largest=ring.derivative(lagrangian,jet+order);
        momenta[momentum+order-1]=largest;
        for(std::size_t k=order-1;k>0;--k) {
            momenta[momentum+k-1]=ring.derivative(lagrangian,jet+k);
            ring.addScaled(momenta[momentum+k-1],derivative(momenta[momentum+k]),{},-1);
        }
        auto euler=ring.derivative(lagrangian,jet);
        ring.addScaled(euler,derivative(momenta[momentum]),{},-1);
        auto witness=ring.zero();
        for(std::size_t k=0;k<=order;++k) {
            auto term=ring.derivative(lagrangian,jet+k);
            for(std::size_t p=0;p<k;++p)term=derivative(term);
            ring.addScaled(witness,term,{},k%2?-1:1);
        }
        if(euler!=witness)
            throw Error(4,"Euler-Lagrange and boundary-momentum variations did not agree exactly.");
        equations.push_back(std::move(euler));
        for(std::size_t k=0;k<order;++k) {
            Monomial velocity{};
            velocity[jet+k+1]=1;
            ring.addScaled(energy,momenta[momentum+k],velocity,1);
        }
        for(std::size_t column=0;column<rows;++column)
            hessian.push_back(ring.derivative(largest,column*columns+order));
    }
    const auto timePartial=hasTime?ring.derivative(lagrangian,jetCount):ring.zero();
    auto energyResidual=derivative(energy);
    ring.addScaled(energyResidual,timePartial,{},1);
    for(std::size_t row=0;row<rows;++row) {
        Monomial velocity{};
        velocity[row*columns+1]=1;
        ring.addScaled(energyResidual,equations[row],velocity,1);
    }
    if(!energyResidual.empty())throw Error(4,"The exact variational energy balance did not verify.");
    const auto matrix=[&](const std::vector<Polynomial>& values,std::size_t columns) {
        auto out=result(ring,values,"exact_variational_identity_verified");
        out["rows"]=values.size()/columns;
        out["columns"]=columns;
        return out;
    };
    auto report=result(ring,equations,"exact_variational_identity_verified","polynomial_formal_variation");
    report["derivative_order"]=order;
    report["coordinate_count"]=rows;
    report["time_translation_invariant"]=timePartial.empty()?1:0;
    report["energy"]=ring.source(energy);
    report["explicit_time_derivative"]=ring.source(timePartial);
    report["energy_identity_residual"]=ring.source(energyResidual);
    report["matrices"]={{"momenta",matrix(momenta,order)},{"highest_derivative_hessian",matrix(hessian,rows)}};
    if(request.contains("constraint_anchor")&&!request.contains("constraints"))
        throw Error(1,"A constraint anchor requires one or more holonomic constraint equations.");
    std::vector<Polynomial> constraints;
    if(request.contains("constraints"))
        constraints=constrainedVariation(ring,request,rows,columns,hasTime,equations,hessian,
                                          energy,timePartial,derivative,matrix,report);
    if(request.contains("boundary")&&!request.contains("generator"))
        throw Error(1,"A variational boundary term requires a Noether generator.");
    if(const auto generator=request.find("generator");generator!=request.end()) {
        if(!generator->is_array()||generator->size()!=rows)
            throw Error(1,"Supply one polynomial Noether generator component per coordinate.");
        const auto checkJetOrder=[&](const Polynomial& polynomial,std::size_t allowed,const char* diagnosis) {
            for(const auto& [powers,coefficient]:polynomial) {
                (void)coefficient;
                for(std::size_t row=0;row<rows;++row)
                    for(std::size_t k=allowed+1;k<columns;++k)
                        if(powers[row*columns+k])throw Error(1,diagnosis);
            }
        };
        auto boundary=ring.zero();
        if(request.contains("boundary"))boundary=ring.polynomial(request.at("boundary"));
        checkJetOrder(boundary,order-1,"The Noether boundary term exceeds the Lagrangian order minus one.");
        auto defect=ring.zero(),charge=ring.zero(),eulerProjection=ring.zero();
        std::vector<Polynomial> pointGenerator;
        ring.addScaled(defect,derivative(boundary),{},-1);
        ring.addScaled(charge,boundary,{},-1);
        for(std::size_t row=0;row<rows;++row) {
            auto variation=ring.polynomial(generator->at(row));
            checkJetOrder(variation,0,"A vertical point generator may depend only on time, positions and parameters.");
            pointGenerator.push_back(variation);
            ring.addScaled(eulerProjection,ring.multiply(equations[row],variation),{},1);
            for(std::size_t k=0;k<=order;++k) {
                const auto partial=ring.derivative(lagrangian,row*columns+k);
                ring.addScaled(defect,ring.multiply(partial,variation),{},1);
                if(k<order) {
                    ring.addScaled(charge,ring.multiply(momenta[row*order+k],variation),{},1);
                    variation=derivative(variation);
                }
            }
        }
        differential_operator::requireExact(ring);
        auto balance=derivative(charge);
        ring.addScaled(balance,eulerProjection,{},1);
        if(balance!=defect)
            throw Error(4,"The Noether charge failed the exact variational balance.");
        bool tangent=true;
        if(!constraints.empty()&&defect.empty()) {
            tangent=tangentConstraintGenerator(ring,constraints,pointGenerator,columns);
            report["noether_constraint_tangency_verified"]=tangent?1:0;
        }
        const bool verified=defect.empty()&&tangent;
        report["noether_status"]=verified?"proved":defect.empty()?"constraint_tangency_unresolved":"disproved";
        report["noether_verified"]=verified?1:0;
        report["noether_defect"]=ring.source(defect);
        if(verified)report["noether_charge"]=ring.source(charge);
    }
    return report;
}
} // namespace variational_jets