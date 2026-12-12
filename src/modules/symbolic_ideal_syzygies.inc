namespace ideal_syzygies {

Json compute(Ring& ring,const Json& request) {
    const auto input=ring.polynomials(request.at("entries"),8);
    if(input.empty()||ring.ids.size()>5)
        throw Error(1,"Use one to eight generators in up to five rational polynomial variables.");
    for(const auto& item:input)
        if(std::any_of(item.begin(),item.end(),[](const auto& term){return degree(term.first)>24;}))
            throw Error(7,"Syzygy input degree exceeds 24.");
    differential_operator::requireExact(ring);

    const auto gb=groebner(ring,input);
    const auto& basis=gb.generators;
    std::vector<std::vector<Polynomial>> rows;
    const auto append=[&](std::vector<Polynomial> relation) {
        const auto leading=std::find_if(relation.begin(),relation.end(),[](const auto& x){return !x.empty();});
        if(leading==relation.end())return;
        const Rational scale=1/leading->rbegin()->second;
        for(auto& cell:relation) {
            auto normalized=ring.zero();
            ring.addScaled(normalized,cell,{},scale);
            cell=std::move(normalized);
        }
        verifyCombination(ring,ring.zero(),ring.zero(),input,relation);
        if(std::find(rows.begin(),rows.end(),relation)!=rows.end())return;
        if(rows.size()==256)throw Error(7,"The polynomial syzygy generating set exceeds 256 rows.");
        rows.push_back(std::move(relation));
    };
    const auto liftQuotients=[&](std::vector<Polynomial>& relation,const Division& reduction) {
        for(std::size_t k=0;k<basis.size();++k) {
            if(reduction.quotients[k].empty())continue;
            for(std::size_t cell=0;cell<input.size();++cell)
                ring.addScaled(relation[cell],ring.multiply(reduction.quotients[k],gb.certificates[k][cell]),{},-1);
        }
    };

    // F=R*G and G=C*F give the presentation relations I-R*C, including
    // zero, duplicated and redundant generators in the caller's order.
    for(std::size_t i=0;i<input.size();++i) {
        const auto reduction=ring.divide(input[i],basis);
        if(!reduction.remainder.empty())
            throw Error(4,"A generator did not reduce to zero in the syzygy presentation.");
        verifyCombination(ring,input[i],ring.zero(),basis,reduction.quotients);
        std::vector<Polynomial> relation(input.size(),ring.zero());
        relation[i]=ring.constant(1);
        liftQuotients(relation,reduction);
        append(std::move(relation));
    }

    std::size_t checked=0;
    for(std::size_t i=0;i<basis.size();++i)for(std::size_t j=i+1;j<basis.size();++j) {
        ring.context.tick();
        const auto& a=basis[i].rbegin()->first;
        const auto& b=basis[j].rbegin()->first;
        const auto head=lcmMonomial(a,b);
        const auto left=quotientMonomial(head,a),right=quotientMonomial(head,b);
        auto s=ring.zero();
        ring.addScaled(s,basis[i],left,1);
        ring.addScaled(s,basis[j],right,-1);
        const auto reduction=ring.divide(s,basis);
        if(!reduction.remainder.empty())
            throw Error(4,"A critical pair did not reduce to zero in the syzygy presentation.");
        verifyCombination(ring,s,ring.zero(),basis,reduction.quotients);
        std::vector<Polynomial> relation(input.size(),ring.zero());
        for(std::size_t k=0;k<input.size();++k) {
            ring.addScaled(relation[k],gb.certificates[i][k],left,1);
            ring.addScaled(relation[k],gb.certificates[j][k],right,-1);
        }
        liftQuotients(relation,reduction);
        append(std::move(relation));
        ++checked;
    }
    std::vector<Polynomial> entries;
    for(auto& row:rows)std::move(row.begin(),row.end(),std::back_inserter(entries));
    auto report=result(ring,entries,"algebraic_certificate_verified","generators_for_the_input_syzygy_module");
    report["rows"]=rows.size();
    report["columns"]=input.size();
    report["evidence"]="verified_critical_pair_relations_and_presentation_maps";
    report["generator_count"]=rows.size();
    report["critical_pairs_verified"]=checked;
    report["groebner_basis_size"]=basis.size();
    return report;
}

} // namespace ideal_syzygies