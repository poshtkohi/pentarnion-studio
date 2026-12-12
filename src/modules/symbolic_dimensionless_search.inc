// A positive rational candidate has a well-defined value for every integer-power group.
inline Json reduceDimensionlessSearch(ScalarContext& context,const Json& request) {
    if(context.approximate()||context.complex())
        throw Error(1,"Dimensionless search reduction requires exact real rational data.");
    const auto rows=request.at("matrix_rows").get<std::size_t>();
    const auto columns=request.at("matrix_columns").get<std::size_t>();
    const auto count=request.at("candidate_rows").get<std::size_t>();
    if(rows<1||rows>16||columns<1||columns>16||count<1||count>128||count*columns>256)
        throw Error(1,"Dimensionless search supports 1 to 16 dimension rows and quantities, with up to 128 candidates and 256 candidate entries.");
    Field rational(context);
    const auto dimensions=exactMatrixInput(readInputs(context,rational,request.at("entries"),{},256),rows,columns);
    const auto candidates=exactMatrixInput(readInputs(context,rational,request.at("candidates"),{},256),count,columns);
    for(const auto& value:candidates.entries) {
        context.tick();
        if(value.scalar<=0||value.radical!=0)
            throw Error(1,"Every candidate quantity must be a positive exact rational.");
    }
    ExactMatrix groupExponents(0,0);
    auto basis=dimensionlessLattice(context,rational,dimensions,&groupExponents);
    std::vector<int> exponent;
    exponent.reserve(groupExponents.entries.size());
    for(const auto& value:groupExponents.entries) {
        context.tick();
        if(value.scalar < -128 || value.scalar > 128)
            throw Error(7,"Dimensionless search exponent magnitude exceeds 128.");
        exponent.push_back(value.scalar.convert_to<int>());
    }

    struct Membership {
        std::size_t group;
        std::size_t firstRow;
    };
    std::map<std::vector<Rational>,Membership> classes;
    std::vector<Number> uniqueValues;
    ExactMatrix partition(count,2);
    for(std::size_t row=0;row<count;++row) {
        context.tick();
        std::vector<Rational> key;
        key.reserve(groupExponents.columns);
        for(std::size_t group=0;group<groupExponents.columns;++group) {
            Number invariant{1,0};
            for(std::size_t column=0;column<columns;++column) {
                context.tick();
                const auto p=exponent[column*groupExponents.columns+group];
                if(p!=0)
                    invariant=rational.multiply(invariant,power(rational,constant(candidates(row,column)),p).front());
            }
            key.push_back(std::move(invariant.scalar));
        }
        const auto [it,inserted]=classes.try_emplace(std::move(key),Membership{classes.size()+1,row+1});
        if(inserted) {
            for(const auto& value:it->first)
                uniqueValues.push_back({value,0});
        }
        partition(row,0).scalar=it->second.group;
        partition(row,1).scalar=it->second.firstRow;
    }
    ExactMatrix values(classes.size(),groupExponents.columns);
    values.entries=std::move(uniqueValues);
    auto result=exactMatrixRepresentation(context,rational,partition);
    result.update(Json{{"dimension_rank",basis.at("dimension_rank")},{"groups",groupExponents.columns},
        {"candidate_count",count},{"class_count",classes.size()},{"discarded_count",count-classes.size()},
        {"group_exponents",std::move(basis)},{"group_values",exactMatrixRepresentation(context,rational,values)},
        {"basis_scope","saturated_integer_nullspace"},{"coefficient_domain","Q"},
        {"representation","exact_dimensionless_candidate_partition"},
        {"verified_input_conditions",verifyConditions(context,rational)},{"conditions",Json::array()},
        {"execution","completed"},{"coverage","complete_for_declared_scope"},
        {"evidence","exact_identity_checked"},{"verification","exact_identity_checked"}});
    return result;
}
