Json subspaceClosure(ScalarContext& context, const Json& request) {
    const auto n = request.at("dimension").get<std::size_t>();
    const auto k = request.at("chart_columns").get<std::size_t>();
    if (!n || n > 6) throw Error(7, "Subspace charts support ambient dimensions 1 through 6.");
    const auto kind = request.at("space_kind").get<std::string>();
    if (kind != "subalgebra" && kind != "left_ideal" && kind != "right_ideal" && kind != "two_sided_ideal")
        throw Error(1, "Choose subalgebra, left_ideal, right_ideal or two_sided_ideal.");
    const auto& chartData = request.at("point");
    const auto& pivotData = request.at("pivot_rows");
    if (!k || k >= n || !chartData.is_array() || chartData.size() != n * k ||
        !pivotData.is_array() || pivotData.size() != k)
        throw Error(1, "Supply an n-by-k chart and k pivot rows with 1 <= k < n.");
    const Table table(context, request);
    std::vector<std::size_t> pivots,freeRows;
    bool selected[6]{};
    for (const auto& item : pivotData) {
        const auto value = readRational(context,item);
        std::size_t row = 0;
        for (; row < n; ++row)
            if (context.isZero(context.sub(value, context.integer(static_cast<int>(row+1))))) break;
        if (row == n || selected[row]) throw Error(1, "Pivot rows must be distinct one-based integers.");
        selected[row] = true;
        pivots.push_back(row);
    }
    for (std::size_t row = 0; row < n; ++row)
        if (!selected[row]) freeRows.push_back(row);

    std::vector<Vector> chart(k);
    for (std::size_t row = 0; row < n; ++row)
        for (std::size_t col = 0; col < k; ++col)
            chart[col].push_back(quadratic_field::parseExact(context, chartData.at(row*k+col)));
    if (context.approximate() || context.complex())
        throw Error(1, "Subspace chart entries must be exact real expressions.");
    for (std::size_t col = 0; col < k; ++col)
        for (std::size_t j = 0; j < k; ++j)
            if (!context.isZero(context.expand(context.sub(chart[col][pivots[j]], context.integer(j == col ? 1 : 0)))))
                throw Error(1, "The specified chart pivot rows must form the identity in supplied order.");

    std::vector<Vector> ambient;
    for (std::size_t i = 0; i < n; ++i) ambient.push_back(basisVector(context,n,i));
    auto pairs = Json::array();
    std::vector<Vector> residuals(freeRows.size());
    bool zero = true, constantContradiction = false;
    const auto appendProducts = [&](const std::vector<Vector>& left,const std::vector<Vector>& right,
                                    std::string_view leftLabel,std::string_view rightLabel) {
        for (std::size_t a = 0; a < left.size(); ++a)
            for (std::size_t b = 0; b < right.size(); ++b) {
                context.tick();
                const auto product = table.multiply(left[a],right[b]);
                pairs.push_back({{"left_space",leftLabel},{"left",a+1},{"right_space",rightLabel},{"right",b+1}});
                for (std::size_t i = 0; i < freeRows.size(); ++i) {
                    auto residual = product[freeRows[i]];
                    for (std::size_t j = 0; j < k; ++j)
                        residual = context.sub(residual, context.mul(chart[j][freeRows[i]],product[pivots[j]]));
                    residual = context.expand(residual);
                    if (!context.isZero(residual)) {
                        zero = false;
                        constantContradiction = constantContradiction ||
                            expressionGraph(context,residual).value("kind",std::string{}) == "rational";
                    }
                    residuals[i].push_back(std::move(residual));
                }
            }
    };
    if (kind == "subalgebra") appendProducts(chart,chart,"chart","chart");
    if (kind == "left_ideal" || kind == "two_sided_ideal") appendProducts(ambient,chart,"ambient","chart");
    if (kind == "right_ideal" || kind == "two_sided_ideal") appendProducts(chart,ambient,"chart","ambient");

    Vector flat;
    for (const auto& row : residuals) flat.insert(flat.end(),row.begin(),row.end());
    auto orderedFree = Json::array();
    for (const auto row : freeRows) orderedFree.push_back(row+1);
    auto guards = Json::array();
    for (const auto& condition : context.conditions())
        guards.push_back({{"relation",condition.relation},{"expression",context.source(condition.expression)}});
    return {{"execution","completed"},{"representation","exact_subspace_chart_equations"},
            {"coverage","chosen_full_rank_pivot_chart"},{"verification","exact_closure_equations"},
            {"evidence","necessary_and_sufficient_by_bilinearity"},{"algebra_id",request.at("algebra_id")},
            {"space_kind",kind},{"ambient_dimension",n},{"subspace_dimension",k},
            {"closure_status",zero?"all_chart_parameters":constantContradiction?"no_chart_parameters":"conditions_required"},
            {"pivot_rows",pivotData},{"free_rows",std::move(orderedFree)},{"pairs",pairs},
            {"rows",freeRows.size()},{"columns",pairs.size()},{"entries",expressionEntries(context,flat)},
            {"conditions",std::move(guards)},{"text","The subspace is closed exactly where all returned residuals vanish."}};
}
