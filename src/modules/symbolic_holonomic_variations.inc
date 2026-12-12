Polynomial removeHighestJets(Ring& ring,const Polynomial& expression,std::size_t rows,std::size_t columns) {
    auto reduced=ring.zero();
    for(const auto& [powers,coefficient]:expression) {
        bool contains=false;
        for(std::size_t i=0;i<rows&&!contains;++i)contains=powers.at((i+1)*columns-1)!=0;
        if(!contains)ring.addTerm(reduced,powers,coefficient);
    }
    return reduced;
}

// Substitute the affine highest-jet coordinates and clear the common
// determinant exactly once.
Polynomial replaceHighestJets(Ring& ring,const Polynomial& expression,const Polynomial& determinant,
                              const std::vector<Polynomial>& numerators,std::size_t columns) {
    auto affine=removeHighestJets(ring,expression,numerators.size(),columns);
    auto replaced=ring.multiply(determinant,affine);
    for(std::size_t i=0;i<numerators.size();++i) {
        const auto axis=(i+1)*columns-1;
        const auto coefficient=ring.derivative(expression,axis);
        Monomial highest{};
        highest.at(axis)=1;
        ring.addScaled(affine,coefficient,highest,1);
        ring.addScaled(replaced,ring.multiply(coefficient,numerators[i]),{},1);
    }
    if(affine!=expression)
        throw Error(4,"A constrained variational identity was not affine in the highest jets.");
    return replaced;
}

struct HolonomicAnchor {
    std::vector<Rational> coordinates;
    Rational determinant;
    bool compatible;
};

template<class MatrixResult>
std::optional<HolonomicAnchor> checkHolonomicAnchor(Ring& ring,const Json& request,std::size_t rows,
        std::size_t columns,const std::vector<Polynomial>& prolonged,const Polynomial& determinant,
        const MatrixResult& matrix,Json& report) {
    if(!request.contains("constraint_anchor"))return {};
    const auto expected=ring.ids.size()-rows;
    const auto values=ring.polynomials(request.at("constraint_anchor"),expected);
    if(values.size()!=expected||std::ranges::any_of(values,[](const auto& p){return !constantPolynomial(p);}))
        throw Error(1,"The constraint anchor needs one exact rational for each lower jet, then time and parameters.");
    differential_operator::requireExact(ring);
    std::vector<Rational> point(ring.ids.size());
    for(std::size_t axis=0,entry=0;axis<ring.ids.size();++axis) {
        if(axis<rows*columns&&(axis+1)%columns==0) {
            if(!ring.derivative(determinant,axis).empty())
                throw Error(4,"The constraint determinant still depends on a solved highest jet.");
            continue;
        }
        point[axis]=constantCoefficient(values[entry++]);
    }
    const auto pivot=exactAt(ring,determinant,point);
    std::vector<Polynomial> residuals;
    for(std::size_t i=0;i<prolonged.size();++i)
        if((i+1)%columns!=0)residuals.push_back(ring.constant(exactAt(ring,prolonged[i],point)));
    const bool lowerCompatible=std::ranges::all_of(residuals,[](const auto& p){return p.empty();});
    report["constraint_determinant_at_anchor"]=ring.source(ring.constant(pivot));
    report["matrices"]["constraint_anchor_residuals"]=matrix(residuals,columns-1);
    report["constraint_anchor_verified"]=0;
    report["constraint_anchor_status"]=!lowerCompatible?"lower_constraints_inconsistent":
        pivot==0?"singular_at_anchor":"lower_jets_compatible";
    return HolonomicAnchor{std::move(point),pivot,lowerCompatible&&pivot!=0};
}

template<class TotalDerivative,class MatrixResult>
std::vector<Polynomial> constrainedVariation(Ring& ring,const Json& request,std::size_t rows,
                       std::size_t columns,bool hasTime,const std::vector<Polynomial>& equations,
                       const std::vector<Polynomial>& hessian,const Polynomial& energy,const Polynomial& timePartial,
                       const TotalDerivative& derivative,const MatrixResult& matrix,Json& report) {
    const auto& input=request.at("constraints");
    if(!input.is_array()||input.empty()||input.size()>rows)
        throw Error(1,"Supply one holonomic constraint per row, with at most as many constraints as coordinates.");
    auto constraints=ring.polynomials(input,rows);
    differential_operator::requireExact(ring);
    const auto count=constraints.size(),highestOrder=columns-1;
    const auto eulerSign=(highestOrder/2)%2?-1:1;
    std::vector<Polynomial> jacobian,tangents,second,top,prolonged,clockPartials;
    for(const auto& constraint:constraints) {
        for(std::size_t i=0;i<rows;++i) {
            for(std::size_t k=1;k<columns;++k)
                if(!ring.derivative(constraint,i*columns+k).empty())
                    throw Error(1,"Holonomic constraints may use positions, time and parameters only.");
            jacobian.push_back(ring.derivative(constraint,i*columns));
        }
        prolonged.push_back(constraint);
        for(std::size_t k=1;k<=highestOrder;++k) {
            auto next=derivative(prolonged.back());
            prolonged.push_back(std::move(next));
            if(k==1)tangents.push_back(prolonged.back());
            if(k==2)second.push_back(prolonged.back());
        }
        top.push_back(prolonged.back());
        clockPartials.push_back(hasTime?ring.derivative(constraint,rows*columns):ring.zero());
    }

    const auto size=rows+count;
    ParameterTable system(size,std::vector<Polynomial>(size+1,ring.zero()));
    std::vector<Polynomial> matrixEntries,right;
    for(std::size_t i=0;i<rows;++i) {
        for(std::size_t j=0;j<rows;++j) {
            auto expected=ring.zero();
            ring.addScaled(expected,hessian[i*rows+j],{},eulerSign);
            if(ring.derivative(equations[i],(j+1)*columns-1)!=expected)
                throw Error(4,"The Euler–Lagrange highest-jet block disagrees with the signed Hessian.");
            ring.addScaled(system[i][j],expected,{},-1);
        }
        for(std::size_t k=0;k<count;++k)ring.addScaled(system[i][rows+k],jacobian[k*rows+i],{},-1);
        system[i][size]=removeHighestJets(ring,equations[i],rows,columns);
    }
    for(std::size_t k=0;k<count;++k) {
        for(std::size_t i=0;i<rows;++i) {
            const auto& expected=jacobian[k*rows+i];
            if(ring.derivative(top[k],(i+1)*columns-1)!=expected)
                throw Error(4,"The highest holonomic prolongation disagrees with the constraint Jacobian.");
            system[rows+k][i]=expected;
        }
        ring.addScaled(system[rows+k][size],removeHighestJets(ring,top[k],rows,columns),{},-1);
    }
    for(const auto& row:system) {
        matrixEntries.insert(matrixEntries.end(),row.begin(),row.end()-1);
        right.push_back(row.back());
    }
    MatrixIndices axes(size);
    std::iota(axes.begin(),axes.end(),std::size_t{0});
    const auto determinant=parameterMinor(ring,system,axes,axes);
    report["constraint_count"]=count;
    report["constraint_highest_order"]=highestOrder;
    report["constraint_determinant"]=ring.source(determinant);
    report["constraint_status"]=determinant.empty()?"singular_kkt":"regular_chart_verified";
    report["constraint_verified"]=determinant.empty()?0:1;
    report["matrices"].update(Json{{"constraint_values",matrix(constraints,1)},
        {"constraint_tangent",matrix(tangents,1)},{"constraint_acceleration",matrix(second,1)},
        {"constraint_prolongations",matrix(prolonged,columns)},
        {"constraint_jacobian",matrix(jacobian,rows)},{"constraint_kkt_matrix",matrix(matrixEntries,size)},
        {"constraint_kkt_right",matrix(right,1)}});
    const auto anchor=checkHolonomicAnchor(ring,request,rows,columns,prolonged,determinant,matrix,report);
    if(determinant.empty())return constraints;

    const auto solved=parameterCramer(ring,system,size,ParameterPivot{axes,axes,determinant},size,false);
    if(!std::ranges::all_of(solved.residuals,[](const auto& residual){return residual.empty();}))
        throw Error(4,"The constrained variational block failed the exact solution identity.");
    const auto midpoint=solved.components.begin()+static_cast<std::ptrdiff_t>(rows);
    const std::vector<Polynomial> highestJets(solved.components.begin(),midpoint);
    const std::vector<Polynomial> multipliers(midpoint,solved.components.end());
    std::vector<Polynomial> reaction(rows,ring.zero());
    for(std::size_t i=0;i<rows;++i) {
        for(std::size_t k=0;k<count;++k)
            ring.addScaled(reaction[i],ring.multiply(jacobian[k*rows+i],multipliers[k]),{},1);
        auto residual=replaceHighestJets(ring,equations[i],determinant,highestJets,columns);
        ring.addScaled(residual,reaction[i],{},1);
        if(!residual.empty())throw Error(4,"The constrained Euler–Lagrange identity failed exact verification.");
    }
    for(const auto& equation:top)
        if(!replaceHighestJets(ring,equation,determinant,highestJets,columns).empty())
            throw Error(4,"The solved highest jets failed exact holonomic tangency.");

    auto reactionPower=ring.zero(),movingPower=ring.zero(),constraintWorkResidual=ring.zero();
    for(std::size_t i=0;i<rows;++i) {
        Monomial velocity{};
        velocity.at(i*columns+1)=1;
        ring.addScaled(reactionPower,reaction[i],velocity,1);
    }
    for(std::size_t k=0;k<count;++k) {
        ring.addScaled(movingPower,ring.multiply(clockPartials[k],multipliers[k]),{},-1);
        ring.addScaled(constraintWorkResidual,ring.multiply(tangents[k],multipliers[k]),{},-1);
    }
    ring.addScaled(constraintWorkResidual,reactionPower,{},1);
    ring.addScaled(constraintWorkResidual,movingPower,{},-1);
    if(!constraintWorkResidual.empty())throw Error(4,"The exact reaction work identity failed verification.");

    const auto energyRate=replaceHighestJets(ring,derivative(energy),determinant,highestJets,columns);
    auto energyResidual=energyRate;
    ring.addScaled(energyResidual,ring.multiply(timePartial,determinant),{},1);
    ring.addScaled(energyResidual,reactionPower,{},-1);
    if(!energyResidual.empty())throw Error(4,"The exact constrained energy balance failed verification.");
    report["constraint_reaction_power_numerator"]=ring.source(reactionPower);
    report["constraint_time_power_numerator"]=ring.source(movingPower);
    report["constrained_energy_rate_numerator"]=ring.source(energyRate);
    report["constraint_work_identity_residual"]=ring.source(constraintWorkResidual);
    report["constraint_energy_balance_residual"]=ring.source(energyResidual);
    report["matrices"].update(Json{{"constraint_highest_jet_numerators",matrix(highestJets,1)},
        {"constraint_multiplier_numerators",matrix(multipliers,1)},{"constraint_reaction_numerators",matrix(reaction,1)}});
    if(highestOrder==2)report["matrices"]["constraint_acceleration_numerators"]=matrix(highestJets,1);

    if(anchor&&anchor->compatible) {
        const auto atAnchor=[&](const std::vector<Polynomial>& input) {
            std::vector<Polynomial> values;
            for(const auto& polynomial:input)
                values.push_back(ring.constant(exactAt(ring,polynomial,anchor->coordinates)/anchor->determinant));
            return matrix(values,1);
        };
        report["matrices"]["constraint_anchor_highest_jets"]=atAnchor(highestJets);
        report["matrices"]["constraint_anchor_multipliers"]=atAnchor(multipliers);
        // On the nonzero determinant patch the companion system is
        // analytic, and the zero lower prolongations are preserved by
        // the verified top tangency identity.
        report["constraint_anchor_verified"]=1;
        report["constraint_anchor_status"]="analytic_local_flow_verified";
    }
    return constraints;
}

bool tangentConstraintGenerator(Ring& ring,const std::vector<Polynomial>& constraints,
                                const std::vector<Polynomial>& generator,std::size_t columns) {
    const auto basis=groebner(ring,constraints);
    if(ring.divide(ring.constant(1),basis.generators).remainder.empty())return false;
    for(const auto& constraint:constraints) {
        auto variation=ring.zero();
        for(std::size_t i=0;i<generator.size();++i)
            ring.addScaled(variation,ring.multiply(ring.derivative(constraint,columns*i),generator[i]),{},1);
        const auto division=ring.divide(variation,basis.generators);
        verifyCombination(ring,variation,division.remainder,basis.generators,division.quotients);
        if(!division.remainder.empty())return false;
    }
    return true;
}
