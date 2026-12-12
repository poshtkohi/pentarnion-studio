Json algebraBasisDimensions(ScalarContext& context,const Table& table,const Json& request) {
    const auto n=table.dimension();
    constexpr std::size_t dimensions=7;
    const auto& entries=request.at("point");
    if(n>8||!entries.is_array()||entries.size()!=n*dimensions||context.approximate()||context.complex())
        throw Error(1,"Use one exact seven-component SI dimension vector per basis element, with dimension at most eight.");
    Vector units;
    for(const auto& entry:entries)units.push_back(readRational(context,entry));
    Vector rows;
    std::size_t nonzero=0,mismatches=0;
    for(std::size_t i=0;i<n;++i)for(std::size_t j=0;j<n;++j) {
        context.tick();
        for(const auto& term:table.product(i,j)) {
            if(++nonzero>384)throw Error(7,"Algebra dimension certificates allow at most 384 nonzero table coefficients.");
            for(const auto position:{i,j,term.output})
                rows.push_back(context.integer(static_cast<int>(position+1)));
            bool dimensionless=true;
            for(std::size_t axis=0;axis<dimensions;++axis) {
                context.tick();
                const auto total=context.add(units[i*dimensions+axis],units[j*dimensions+axis]);
                const auto& target=units[term.output*dimensions+axis];
                const auto required=context.sub(total,target);
                if(!context.equal(context.add(required,target),total))
                    throw Error(4,"A structure coefficient failed the exact unit balance.");
                dimensionless=dimensionless&&context.isZero(required);
                rows.push_back(required);
            }
            mismatches+=!dimensionless;
        }
    }
    return {{"execution","completed"},{"representation","exact_structure_coefficient_dimensions"},
        {"verification","algebraic_certificate_verified"},{"coverage","all_nonzero_ordered_table_entries"},
        {"evidence","exact_si_exponent_balance"},{"coefficient_domain","rational"},
        {"algebra_id",request.at("algebra_id")},{"entries",expressionEntries(context,rows)},
        {"rows",nonzero},{"columns",dimensions+3},{"structure_terms_checked",nonzero},
        {"non_dimensionless_terms",mismatches},{"dimensionless_compatible",mismatches==0?1:0},
        {"definition","Each row lists one-based (left,right,output), then the seven required coefficient dimensions."}};
}