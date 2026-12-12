    std::optional<Value> wordFitCall(const Expr& expression, const std::vector<Value>& arguments) {
        if (expression.text != "wordfit") return {};
        const auto span = expression.span;
        if (arguments.size() < 2 || arguments.size() > 3)
            fail("R2600", "Use wordfit(samples, dictionary[, options]).", span);

        const auto samples = numericArray(arguments[0], span);
        const auto dictionary = numericArray(arguments[1], span);
        NumericArray offset;
        research::WordFitOptions settings;
        if (arguments.size() == 3) {
            const auto* options = recordFields(arguments[2]);
            if (!options) fail("R2600", "Word fit options require a record.", span);
            for (const auto& [name, value] : *options) {
                if (name == "window" || name == "structural_rank") {
                    const auto number = integer(value, span);
                    if (number < 0 || number > 128)
                        fail("R2600", "A word fit window or rank is outside its supported range.", span);
                    if (name == "window") settings.window = static_cast<std::size_t>(number);
                    else settings.structuralRank = static_cast<std::size_t>(number);
                } else if (name == "rank_tolerance") settings.rankTolerance = real(value, span);
                else if (name == "fit_tolerance") settings.fitTolerance = real(value, span);
                else if (name == "group_threshold") settings.groupThreshold = real(value, span);
                else if (name == "offset") offset = numericArray(value, span);
                else if (name == "groups") {
                    const auto groups = numericArray(value, span);
                    if (groups.components != 1 || (groups.rows != 1 && groups.columns != 1) ||
                        groups.values.size() != dictionary.columns)
                        fail("R2600", "Supply one group label per dictionary column.", span);
                    for (const double label : groups.values) {
                        if (label < 1 || label > std::numeric_limits<std::uint32_t>::max() || label != std::trunc(label))
                            fail("R2600", "Word fit groups require positive integer labels.", span);
                        settings.groups.push_back(static_cast<std::uint32_t>(label));
                    }
                } else fail("R2600", "Unknown word fit option: " + name, span);
            }
        }
        if (samples.components != 1 || dictionary.components != 1 || offset.components != 1)
            fail("R2600", "Use real coordinate matrices for the observations, dictionary and offset.", span);

        research::WordFitResult fitted;
        try {
            fitted = research::fitWordTrajectories(
                {samples.values,samples.rows,samples.columns},
                {dictionary.values,dictionary.rows,dictionary.columns},
                {offset.values,offset.rows,offset.columns},
                settings,[&](std::size_t work) { chargeNumericWork(work, span); });
        } catch (const Failure&) {
            throw;
        } catch (const std::exception& error) {
            fail("R2600", error.what(), span);
        }
        const auto vector = [&](const std::vector<double>& values) {
            return numericResult(values,values.size(),1,1,span);
        };
        return makeRecord({
            {"status",fitted.status},{"method",std::string("composite_trapezoid_on_observed_paths")},
            {"coefficients",vector(fitted.coefficients)},
            {"singular_values",vector(fitted.normalizedSingularValues)},
            {"column_scales",vector(fitted.columnScales)},
            {"active_columns",vector(fitted.activeColumns)},
            {"rank",I(fitted.rank)},{"selected_rank",I(fitted.selectedRank)},
            {"structural_rank",settings.structuralRank ? I(*settings.structuralRank) : I(-1)},
            {"structural_rank_conflict",I(fitted.structuralRankConflict)},
            {"training_windows",I(fitted.trainingWindows)},{"heldout_windows",I(fitted.heldoutWindows)},
            {"training_trajectories",I(fitted.trainingTrajectories)},{"heldout_trajectories",I(fitted.heldoutTrajectories)},
            {"training_compatible",I(fitted.trainingCompatible)},{"heldout_compatible",I(fitted.heldoutCompatible)},
            {"training_rms",fitted.trainingRms},{"training_relative_residual",fitted.trainingRelativeResidual},
            {"heldout_rms",fitted.heldoutRms},{"heldout_relative_residual",fitted.heldoutRelativeResidual},
            {"normalized_rcond",fitted.normalizedReciprocalCondition}},span);
    }

