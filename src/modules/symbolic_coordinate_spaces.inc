Json coordinateSpaces(ScalarContext& context, const Json& request) {
    const auto n = request.at("dimension").get<std::size_t>();
    if (!n || n > 10) throw Error(7, "Coordinate space enumeration supports dimensions 1 through 10.");
    const auto& size = request.at("subspace_dimension");
    if (!size.is_number_integer() || size.get<std::int64_t>() < 0 ||
        size.get<std::size_t>() > n)
        throw Error(1, "The coordinate subspace dimension must be between zero and the ambient dimension.");
    const auto k = size.get<unsigned>();
    const auto kind = request.at("space_kind").get<std::string>();
    if (kind != "subalgebra" && kind != "left_ideal" && kind != "right_ideal" && kind != "two_sided_ideal")
        throw Error(1, "Choose subalgebra, left_ideal, right_ideal or two_sided_ideal.");
    const Table table(context, request);
    const auto contains = [](unsigned mask, std::size_t index) { return (mask & (1u << index)) != 0; };
    const auto validPair = [&](unsigned mask, std::size_t a, std::size_t b) {
        const bool left = contains(mask, a), right = contains(mask, b);
        if (kind == "subalgebra") return left && right;
        if (kind == "left_ideal") return right;
        if (kind == "right_ideal") return left;
        return left || right;
    };
    auto rejections = Json::array();
    std::vector<unsigned> accepted;
    std::size_t tested = 0;
    for (unsigned mask = 0; mask < (1u << n); ++mask) {
        context.tick();
        if (static_cast<unsigned>(std::popcount(mask)) != k) continue;
        ++tested;
        const auto rejection = [&]() -> std::optional<Json> {
            for (std::size_t row = 0; row < n; ++row)
                for (std::size_t column = 0; column < n; ++column) {
                    context.tick();
                    if (!validPair(mask, row, column)) continue;
                    for (const auto& coefficient : table.product(row, column)) {
                        if (contains(mask, coefficient.output)) continue;
                        auto subset = Json::array();
                        for (std::size_t index = 0; index < n; ++index)
                            if (contains(mask, index)) subset.push_back(index + 1);
                        return Json{{"basis_subset", std::move(subset)}, {"left", row + 1},
                                    {"right", column + 1}, {"outside", coefficient.output + 1},
                                    {"coefficient", context.source(coefficient.value)}};
                    }
                }
            return {};
        }();
        if (rejection) rejections.push_back(*rejection);
        else accepted.push_back(mask);
    }

    std::size_t expected = 1;
    for (std::size_t i = 0; i < k; ++i) expected = expected * (n - i) / (i + 1);
    if (expected != tested || tested != accepted.size() + rejections.size())
        throw Error(4, "The fixed-dimension coordinate enumeration failed its coverage check.");
    auto entries = Json::array();
    for (std::size_t row = 0; row < n; ++row)
        for (const auto mask : accepted) {
            context.tick();
            entries.push_back(contains(mask, row) ? "1" : "0");
        }
    return {{"execution", "completed"}, {"representation", "coordinate_space_family"},
            {"verification", "exact_coordinate_closure_verified"}, {"coverage", "all_coordinate_subspaces"},
            {"evidence", "exhaustive_basis_pair_checks"}, {"algebra_id", request.at("algebra_id")},
            {"space_kind", kind}, {"ambient_dimension", n}, {"subspace_dimension", k},
            {"candidate_count", tested}, {"space_count", accepted.size()}, {"excluded_count", rejections.size()},
            {"rejections", std::move(rejections)}, {"rows", n}, {"columns", accepted.size()},
            {"entries", std::move(entries)}, {"text", std::to_string(accepted.size()) + " of " +
              std::to_string(tested) + " coordinate subspaces satisfy the chosen closure condition."}};
}
