// The additive compound of the scalar indicial companion over Q[a]/(F(a)).
std::vector<Polynomial> residueCompoundCharacteristic(ParameterField& field,fuchsian_algebraic::ResidueField& residue,
        const std::vector<Polynomial>& scalar,const exterior_factor::Coordinates& coordinates) {
    auto& ring=field.ring;
    const auto unit=ring.constant(1);
    Column companion;
    for(const auto& coefficient:scalar)
        companion.push_back(field.fromFraction({coefficient,unit}));
    const auto action=exterior_factor::exteriorAction(field,companion,coordinates);
    const auto size=action.size();
    struct ResidueTerm {
        std::size_t column;
        Polynomial value;
    };
    std::vector<std::vector<ResidueTerm>> sparse;
    for(const auto& row:action) {
        auto& terms=sparse.emplace_back();
        for(const auto& term:row) {
            auto fraction=field.toFraction(term.coefficient);
            if(fraction.denominator!=unit)
                throw Error(4,"A pole-field companion coefficient acquired a rational denominator.");
            terms.push_back({term.coordinate,std::move(fraction.numerator)});
        }
    }
    using Matrix=std::vector<std::vector<Polynomial>>;
    const std::vector<Polynomial> zeroRow(size,ring.zero());
    Matrix current(size,zeroRow);
    for(std::size_t row=0;row<size;++row)current[row][row]=unit;
    std::vector<Polynomial> characteristic(size+1,ring.zero());
    characteristic.back()=unit;
    // Faddeev–LeVerrier over a characteristic-zero field, with exact reduction modulo F.
    for(std::size_t i=1;i<=size;++i) {
        Matrix next(size,zeroRow);
        for(std::size_t row=0;row<size;++row)
            for(const auto& term:sparse[row])
                for(std::size_t col=0;col<size;++col) {
                    ring.context.tick();
                    if(current[term.column][col].empty())continue;
                    ring.addScaled(next[row][col],residue.multiply(term.value,current[term.column][col]),{},1);
                }
        auto& coefficient=characteristic[size-i];
        const Rational negativeInverse=-Rational(1)/i;
        for(std::size_t row=0;row<size;++row)
            ring.addScaled(coefficient,next[row][row],{},negativeInverse);
        for(std::size_t row=0;row<size;++row)
            ring.addScaled(next[row][row],coefficient,{},1);
        current=std::move(next);
    }
    if(!std::ranges::all_of(current,[](const auto& row) {
        return std::ranges::all_of(row,[](const auto& entry){return entry.empty();});
    })) throw Error(4,"The pole-field additive compound failed its exact characteristic identity.");
    return characteristic;
}

std::vector<fuchsian_algebraic::Choice> algebraicLocalChoices(ParameterField& field,
    const fuchsian_algebraic::Pole& pole,const exterior_factor::Coordinates& coordinates,
    unsigned maxWeight,Json& report) {
    auto& ring=field.ring;
    fuchsian_algebraic::ResidueField residue{ring,pole.divisor};
    auto characteristic=residueCompoundCharacteristic(field,residue,pole.indicialCoefficients,coordinates);
    auto norm=ring.zero();
    auto roots=fuchsian_algebraic::localRoots(residue,characteristic,norm);
    auto certificate=Json{{"pole_divisor",ring.source(pole.divisor)},{"compound_indicial_norm",ring.source(norm)},
                          {"residue_polynomials",Json::array()}};
    const auto weight=ring.constant(maxWeight);
    const auto slope=ring.derivative(pole.divisor,0);
    std::vector<fuchsian_algebraic::Choice> output;
    for(auto& root:roots) {
        const auto expression=ring.source(root);
        ring.addScaled(root,weight,{},-1);
        output.push_back(fuchsian_algebraic::poleChoice(field,residue,root,slope));
        certificate["residue_polynomials"].push_back({{"compound_exponent",expression},
            {"gauge_exponent",ring.source(root)},{"gauge_trace",output.back().trace.str()}});
    }
    report.push_back(std::move(certificate));
    return output;
}
