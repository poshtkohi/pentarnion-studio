struct GuardedJetBasis {
    std::vector<Polynomial> equations;
    Json proof;
};

std::optional<GuardedJetBasis> guardedJetBasis(Ring& ring,const std::vector<Polynomial>& seeds,
                                             const Polynomial& guard,Texts& text) {
    if(guard.empty()||constantPolynomial(guard))return {};
    auto coordinates=ring.ids;
    coordinates.insert(coordinates.begin(),uniqueCoordinate(ring.ids,"__dae_graph_inverse"));
    differential_elimination::BranchIdeal local(ring.context,coordinates,1,seeds,guard);
    GuardedJetBasis result;
    auto evidence=Json::array();
    for(std::size_t i=0;i<local.basis.generators.size();++i) {
        const auto& equation=local.basis.generators[i];
        if(usesCoordinate(equation,0))continue;
        const auto& membership=local.basis.certificates[i];
        verifyCombination(local.ring,equation,local.ring.zero(),local.generators,membership);
        result.equations.push_back(differential_decomposition::project(ring,equation,1));
        evidence.push_back({{"equation",text.encode(ring,result.equations.back())},
                            {"membership",text.list(local.ring,membership)}});
    }
    result.proof={{"coordinates",coordinates},{"guard",text.encode(ring,guard)},
                  {"localized_generators",text.list(local.ring,local.generators)},
                  {"contracted_equations",std::move(evidence)}};
    return result;
}

std::optional<Json> proveJetPivotNonzero(Ring& ring,const Groebner& basis,const Polynomial& guard,
                                        const Polynomial& coefficient,Texts& text) {
    if(constantPolynomial(coefficient))
        return Json{{"method","nonzero_rational_constant"}};
    const auto constant=coefficient.find(Monomial{});
    if(constant!=coefficient.end()) {
        const bool positive=constant->second>0;
        const bool sameSignEvenPowers=std::all_of(coefficient.begin(),coefficient.end(),[&](const auto& term) {
            return (term.second>0)==positive&&std::all_of(term.first.begin(),term.first.end(),
                                                        [](auto power){return power%2==0;});
        });
        if(sameSignEvenPowers)
            return Json{{"method","strict_sign_even_powers"},
                        {"constant_bound",text.encode(ring,ring.constant(constant->second))}};
    }
    const auto multiple=ring.divide(guard,{coefficient});
    verifyCombination(ring,guard,multiple.remainder,std::vector<Polynomial>{coefficient},multiple.quotients);
    if(multiple.remainder.empty())
        return Json{{"method","divisor_of_declared_guard"},{"quotient",text.encode(ring,multiple.quotients[0])}};

    auto coordinates=ring.ids;
    const std::size_t offset=constantPolynomial(guard)?0:1;
    if(offset)coordinates.insert(coordinates.begin(),uniqueCoordinate(ring.ids,"__dae_pivot_inverse"));
    auto violated=basis.generators;
    violated.push_back(coefficient);
    differential_elimination::BranchIdeal local(ring.context,coordinates,offset,violated,guard);
    const auto one=local.ring.constant(1);
    const auto unit=local.ring.divide(one,local.basis.generators);
    verifyCombination(local.ring,one,unit.remainder,local.basis.generators,unit.quotients);
    if(!unit.remainder.empty())return {};

    std::vector<Polynomial> identity(local.generators.size(),local.ring.zero());
    for(std::size_t i=0;i<unit.quotients.size();++i)
        for(std::size_t j=0;j<identity.size();++j)
            local.ring.addScaled(identity[j],local.ring.multiply(unit.quotients[i],local.basis.certificates[i][j]),{},1);
    verifyCombination(local.ring,one,local.ring.zero(),local.generators,identity);
    return Json{{"method","localized_unit_identity"},{"coordinates",coordinates},
                {"generators",text.list(local.ring,local.generators)},{"unit_membership",text.list(local.ring,identity)}};
}

struct RationalJetGraph {
    std::vector<bool> pivots;
    Json formulas;
};

std::optional<RationalJetGraph> rationalJetGraph(Ring& ring,const Groebner& basis,const Polynomial& guard,
                                               std::optional<std::size_t> clock,Texts& text) {
    struct Formula {
        std::size_t axis;
        Polynomial numerator,denominator;
    };
    std::vector<Formula> formulas;
    RationalJetGraph result{std::vector<bool>(ring.ids.size(),false),Json::array()};
    for(const auto& equation:basis.generators) {
        const auto& leading=equation.rbegin()->first;
        const auto axis=static_cast<std::size_t>(std::find_if(leading.begin(),leading.end(),
                                                            [](auto power){return power!=0;})-leading.begin());
        if(axis>=ring.ids.size()||leading[axis]!=1||result.pivots[axis]||(clock&&axis==*clock))return {};
        result.pivots[axis]=true;
        Formula formula{axis,ring.zero(),ring.zero()};
        for(const auto& [powers,coefficient]:equation) {
            auto term=powers;
            const auto exponent=std::exchange(term[axis],0);
            if(exponent>1)return {};
            if(exponent)ring.addTerm(formula.denominator,term,coefficient);
            else ring.addTerm(formula.numerator,term,-coefficient);
        }
        Monomial pivot{};
        pivot[axis]=1;
        auto recomposed=ring.zero();
        ring.addScaled(recomposed,formula.denominator,pivot,1);
        ring.addScaled(recomposed,formula.numerator,{},-1);
        if(recomposed!=equation)throw Error(4,"A rational DAE graph formula failed reconstruction.");
        formulas.push_back(std::move(formula));
    }
    for(const auto& formula:formulas) {
        // Formulas may depend on later pivots, which are evaluated first.
        for(std::size_t i=0;i<=formula.axis;++i)
            if(usesCoordinate(formula.numerator,i)||usesCoordinate(formula.denominator,i))return {};
        if(clock&&formula.axis>*clock&&
           (usesCoordinate(formula.numerator,*clock)||usesCoordinate(formula.denominator,*clock)))return {};
    }
    for(const auto& formula:formulas) {
        auto proof=proveJetPivotNonzero(ring,basis,guard,formula.denominator,text);
        if(!proof)return {};
        result.formulas.push_back({{"pivot",ring.ids[formula.axis]},
            {"numerator",text.encode(ring,formula.numerator)},{"denominator",text.encode(ring,formula.denominator)},
            {"nonzero_proof",std::move(*proof)}});
    }
    return result;
}

struct AffineVelocityRow {
    Polynomial equation;
    std::vector<Polynomial> coefficients;
    Polynomial right;
};

std::optional<AffineVelocityRow> affineVelocityRow(Ring& ring,const Polynomial& equation,std::size_t n) {
    if(n>Monomial{}.size())return {};
    AffineVelocityRow row{equation,std::vector<Polynomial>(n,ring.zero()),ring.zero()};
    for(const auto& [powers,coefficient]:equation) {
        auto term=powers;
        std::size_t axis=n;
        for(std::size_t i=0;i<powers.size()&&i<n;++i) {
            if(!powers[i])continue;
            if(axis<n||powers[i]!=1)return {};
            axis=i;
            term.at(i)=0;
        }
        if(axis<n)ring.addTerm(row.coefficients[axis],term,coefficient);
        else ring.addTerm(row.right,term,-coefficient);
    }
    if(std::ranges::all_of(row.coefficients,[](const auto& entry){return entry.empty();}))return {};
    auto recomposed=ring.zero();
    for(std::size_t i=0;i<n;++i) {
        Monomial velocity{};
        velocity[i]=1;
        ring.addScaled(recomposed,row.coefficients[i],velocity,1);
    }
    ring.addScaled(recomposed,row.right,{},-1);
    if(recomposed!=equation)throw Error(4,"A coupled DAE velocity equation failed reconstruction.");
    return row;
}

std::optional<Json> certifyVelocityBlock(Ring& ring,const Groebner& basis,const Polynomial& guard,
                                         const std::vector<AffineVelocityRow>& rows,
                                         const std::vector<bool>& selectedRows,const std::vector<bool>& selectedColumns,
                                         const std::vector<Polynomial>& stateEquations,Texts& text) {
    std::vector<std::size_t> pivotColumns,freeColumns;
    for(std::size_t col=0;col<selectedColumns.size();++col)
        (selectedColumns[col]?pivotColumns:freeColumns).push_back(col);

    Matrix coefficients;
    std::vector<Polynomial> right,source;
    for(std::size_t i=0;i<rows.size();++i) {
        if(!selectedRows[i])continue;
        auto& selected=coefficients.emplace_back();
        for(const auto col:pivotColumns)selected.push_back(rows[i].coefficients[col]);
        auto adjusted=rows[i].right;
        for(const auto col:freeColumns) {
            Monomial control{};
            control.at(col)=1;
            ring.addScaled(adjusted,rows[i].coefficients[col],control,-1);
        }
        auto reproduced=ring.zero();
        for(std::size_t col=0;col<pivotColumns.size();++col) {
            Monomial velocity{};
            velocity.at(pivotColumns[col])=1;
            ring.addScaled(reproduced,selected[col],velocity,1);
        }
        ring.addScaled(reproduced,adjusted,{},-1);
        if(reproduced!=rows[i].equation)
            throw Error(4,"A coupled DAE equation changed when its free controls were retained.");
        right.push_back(std::move(adjusted));
        source.push_back(rows[i].equation);
    }
    const auto delta=determinant(ring,coefficients);
    if(delta.empty())return {};
    auto nonzero=proveJetPivotNonzero(ring,basis,guard,delta,text);
    if(!nonzero)return {};

    const auto n=coefficients.size();
    std::vector<Polynomial> numerators;
    for(std::size_t col=0;col<n;++col) {
        auto replaced=coefficients;
        for(std::size_t row=0;row<n;++row)replaced[row][col]=right[row];
        numerators.push_back(determinant(ring,replaced));
    }
    for(std::size_t row=0;row<n;++row) {
        auto remainder=ring.multiply(delta,right[row]);
        for(std::size_t col=0;col<n;++col)
            ring.addScaled(remainder,ring.multiply(coefficients[row][col],numerators[col]),{},-1);
        if(!remainder.empty())throw Error(4,"A coupled DAE Cramer identity failed verification.");
    }

    auto solved=stateEquations;
    auto solvedMembership=Json::array();
    for(std::size_t i=0;i<n;++i) {
        Monomial velocity{};
        velocity.at(pivotColumns[i])=1;
        auto equation=ring.zero();
        ring.addScaled(equation,delta,velocity,1);
        ring.addScaled(equation,numerators[i],{},-1);
        const auto division=ring.divide(equation,basis.generators);
        verifyCombination(ring,equation,division.remainder,basis.generators,division.quotients);
        if(!division.remainder.empty())throw Error(4,"A coupled DAE velocity formula does not follow from the first-jet basis.");
        solvedMembership.push_back({{"equation",text.encode(ring,equation)},
                                    {"quotients",text.list(ring,division.quotients)}});
        solved.push_back(std::move(equation));
    }
    auto domain=guard;
    differential_elimination::retainNonzero(ring,domain,delta);
    auto coordinates=ring.ids;
    const std::size_t offset=constantPolynomial(domain)?0:1;
    if(offset)coordinates.insert(coordinates.begin(),uniqueCoordinate(ring.ids,"__dae_block_inverse"));
    differential_elimination::BranchIdeal local(ring.context,coordinates,offset,solved,domain);
    auto originalMembership=Json::array();
    for(const auto& equation:basis.generators) {
        const auto lifted=liftPolynomial(local.ring,equation,offset,ring.ids.size());
        const auto division=local.ring.divide(lifted,local.basis.generators);
        verifyCombination(local.ring,lifted,division.remainder,local.basis.generators,division.quotients);
        if(!division.remainder.empty())return {};
        originalMembership.push_back({{"equation",text.encode(local.ring,lifted)},
                                       {"quotients",text.list(local.ring,division.quotients)}});
    }
    auto matrix=Json::array(),localMembership=Json::array();
    for(const auto& row:coefficients)matrix.push_back(text.list(ring,row));
    for(const auto& row:local.basis.certificates)localMembership.push_back(text.list(local.ring,row));
    auto pivotNames=Json::array(),freeNames=Json::array();
    for(const auto col:pivotColumns)pivotNames.push_back(ring.ids[col]);
    for(const auto col:freeColumns)freeNames.push_back(ring.ids[col]);
    return Json{{"source_equations",text.list(ring,source)},{"coefficient_matrix",std::move(matrix)},
        {"pivot_velocity_symbols",std::move(pivotNames)},{"free_velocity_symbols",std::move(freeNames)},
        {"right",text.list(ring,right)},{"determinant",text.encode(ring,delta)},
        {"determinant_nonzero",std::move(*nonzero)},{"velocity_numerators",text.list(ring,numerators)},
        {"solved_membership",std::move(solvedMembership)},{"localized_coordinates",coordinates},
        {"localized_generators",text.list(local.ring,local.generators)},
        {"localized_basis",text.list(local.ring,local.basis.generators)},
        {"localized_basis_membership",std::move(localMembership)},
        {"original_basis_membership",std::move(originalMembership)}};
}

struct CoupledJetGraph {
    std::vector<bool> pivots;
    Json stateFormulas,block;
};

std::optional<CoupledJetGraph> coupledJetGraph(Ring& ring,const Groebner& basis,const Polynomial& guard,
                                              std::size_t n,std::optional<std::size_t> clock,Texts& text) {
    Groebner state;
    std::vector<AffineVelocityRow> rows;
    for(const auto& equation:basis.generators) {
        if(!usesJet(equation,n))state.generators.push_back(equation);
        else if(auto affine=affineVelocityRow(ring,equation,n))rows.push_back(std::move(*affine));
    }
    if(rows.empty())return {};
    auto stateProof=text;
    auto graph=rationalJetGraph(ring,state,guard,clock,stateProof);
    if(!graph)return {};

    // A square minor determines its pivot velocities. A lower-rank chart
    // is accepted only if every other row follows with the remaining
    // velocity coordinates free on the same open domain.
    for(auto rank=std::min(rows.size(),n);rank>0;--rank) {
        std::vector<bool> selectedRows(rows.size(),false);
        std::fill_n(selectedRows.begin(),rank,true);
        do {
            std::vector<bool> selectedColumns(n,false);
            std::fill_n(selectedColumns.begin(),rank,true);
            do {
                ring.context.tick();
                auto candidate=stateProof;
                auto proof=certifyVelocityBlock(ring,basis,guard,rows,selectedRows,selectedColumns,
                                                state.generators,candidate);
                if(!proof)continue;
                text=candidate;
                std::copy(selectedColumns.begin(),selectedColumns.end(),graph->pivots.begin());
                return CoupledJetGraph{std::move(graph->pivots),std::move(graph->formulas),std::move(*proof)};
            } while(std::prev_permutation(selectedColumns.begin(),selectedColumns.end()));
        } while(std::prev_permutation(selectedRows.begin(),selectedRows.end()));
    }
    return {};
}
