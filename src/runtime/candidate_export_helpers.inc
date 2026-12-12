    static std::string candidatePathText(const Value& value, SourceSpan span) {
        const auto* path = std::get_if<std::string>(&value);
        if (!path) fail("R2054", "Candidate output paths must be strings.", span);
        return *path;
    }

    using CandidateAxes = std::array<std::size_t, 3>;
    static constexpr std::array<std::string_view, 5> candidateBasis{{"1", "i", "j", "k", "ell"}};

    static std::optional<CandidateAxes> candidateProjectionAxes(std::string_view text) {
        CandidateAxes axes{};
        std::array<bool, candidateBasis.size()> used{};
        for (std::size_t index = 0; index < axes.size(); ++index) {
            const auto comma = text.find(',');
            const bool needsComma = index + 1 < axes.size();
            if (needsComma != (comma != std::string_view::npos)) return std::nullopt;

            auto label = text.substr(0, comma);
            const auto first = label.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) return std::nullopt;
            label = label.substr(first, label.find_last_not_of(" \t\r\n") - first + 1);
            if (label == "l" || label == "ℓ") label = "ell";
            const auto basisEntry = std::find(candidateBasis.begin(), candidateBasis.end(), label);
            if (basisEntry == candidateBasis.end()) return std::nullopt;
            const auto coordinate = static_cast<std::size_t>(basisEntry - candidateBasis.begin());
            if (used[coordinate]) return std::nullopt;
            used[coordinate] = true;
            axes[index] = coordinate;
            if (needsComma) text.remove_prefix(comma + 1);
        }
        return axes;
    }

    struct CandidatePlotOptions {
        plotting::PngOptions images;
        std::size_t trajectorySamples = 0;
        bool automaticProjection = false;
        bool showLyapunov = false;
        std::optional<CandidateAxes> requestedAxes;
    };

    CandidatePlotOptions candidatePlotOptions(const std::vector<Value>& args, SourceSpan span) const {
        CandidatePlotOptions result;
        auto& images = result.images;
        images.width = 920;
        images.height = 620;
        images.cancellation = options_.cancellation;
        if (args.size() != 7) return result;

        const auto* fields = recordFields(args[6]);
        if (!fields) fail("R2054", "Candidate plot settings require an options record.", span);
        for (const auto& [key, field] : *fields) {
            if (key == "trajectory_projection") {
                const auto* projection = std::get_if<std::string>(&field);
                if (projection && *projection == "fixed") continue;
                if (projection && *projection == "auto") {
                    result.automaticProjection = true;
                    continue;
                }
                if (projection) result.requestedAxes = candidateProjectionAxes(*projection);
                if (!result.requestedAxes) {
                    fail("R2054", "Candidate trajectory_projection must be fixed, auto, or three distinct "
                        "comma-separated axes from 1, i, j, k, ell (for example, 1,j,ell).", span);
                }
                continue;
            }
            const bool isAnnotation = key == "show_lyapunov";
            const bool isSampleCount = key == "trajectory_samples";
            if (!isAnnotation && !isSampleCount && key != "width" && key != "height") {
                fail("R2054", "Unknown candidate plot option: " + key, span);
            }
            const auto* integer = std::get_if<I>(&field);
            const auto* real = std::get_if<double>(&field);
            const auto* flag = isAnnotation ? std::get_if<BooleanValue>(&field) : nullptr;
            const double number = flag ? static_cast<double>(flag->value) :
                (integer ? static_cast<double>(*integer) :
                (real ? *real : std::numeric_limits<double>::quiet_NaN()));
            const int minimum = isAnnotation ? 0 : (isSampleCount ? 2 : (key == "width" ? 160 : 120));
            const int maximum = isAnnotation ? 1 : (isSampleCount ? 100000 : 16000);
            if (!std::isfinite(number) || std::trunc(number) != number || number < minimum || number > maximum) {
                fail("R2054", "Candidate plot " + key + " must be an integer from " +
                    std::to_string(minimum) + " to " + std::to_string(maximum) + ".", span);
            }
            if (isAnnotation) {
                result.showLyapunov = number == 1;
            } else if (isSampleCount) {
                result.trajectorySamples = static_cast<std::size_t>(number);
            } else {
                (key == "width" ? images.width : images.height) = static_cast<int>(number);
            }
        }
        if (static_cast<std::size_t>(images.width) * images.height > images.maximumPixels) {
            fail("R2054", "Candidate images are limited to 16000000 pixels.", span);
        }
        images.compress = true;
        images.mathTypography = true;
        return result;
    }

    using CandidateCovariance = std::array<std::array<double, 5>, 5>;

    struct CandidateTrajectoryView {
        CandidateAxes axes{{1, 2, 3}};
        std::array<double, 5> spectrumFractions{};
        std::array<double, 5> lower{};
        std::array<double, 5> upper{};
        double fullOrthogonalFraction = 0;
        double projectionOrthogonalFraction = 0;
        double projectionVarianceFraction = 0;
        double screenVarianceFraction = 0;
        double cameraAzimuth = -45;
        double cameraElevation = 35.264389682754654;
        std::size_t resolvedDimensions = 0;
    };

    static std::array<double, 5> candidateCovarianceSpectrum(CandidateCovariance covariance,
            std::size_t dimension) {
        // Cyclic Jacobi rotations for a positive semidefinite matrix of order at most five.
        double diagonalScale = 0;
        for (std::size_t i = 0; i < dimension; ++i) diagonalScale += covariance[i][i];
        const auto tolerance = 8.0 * std::numeric_limits<double>::epsilon() * diagonalScale;
        for (int sweep = 0; sweep < 20; ++sweep) {
            bool rotated = false;
            for (std::size_t i = 0; i < dimension; ++i) {
                for (auto j = i + 1; j < dimension; ++j) {
                    const auto offDiagonal = covariance[i][j];
                    if (std::abs(offDiagonal) <= tolerance) continue;
                    const double angle = 0.5 * std::atan2(2.0 * offDiagonal, covariance[j][j] - covariance[i][i]);
                    const double c = std::cos(angle);
                    const double s = std::sin(angle);
                    const double ii = covariance[i][i];
                    const double jj = covariance[j][j];
                    covariance[i][i] = c * c * ii - 2.0 * s * c * offDiagonal + s * s * jj;
                    covariance[j][j] = s * s * ii + 2.0 * s * c * offDiagonal + c * c * jj;
                    covariance[i][j] = covariance[j][i] = 0;
                    for (std::size_t k = 0; k < dimension; ++k) {
                        if (k == i || k == j) continue;
                        const auto ki = covariance[k][i];
                        const auto kj = covariance[k][j];
                        covariance[k][i] = covariance[i][k] = c * ki - s * kj;
                        covariance[k][j] = covariance[j][k] = s * ki + c * kj;
                    }
                    rotated = true;
                }
            }
            if (!rotated) break;
        }
        std::array<double, 5> eigenvalues{};
        for (std::size_t i = 0; i < dimension; ++i) eigenvalues[i] = std::max(0.0, covariance[i][i]);
        std::sort(eigenvalues.begin(), eigenvalues.end(), std::greater<double>());
        return eigenvalues;
    }

    static CandidateTrajectoryView candidateTrajectoryView(const std::vector<double>& values,
            std::size_t firstSample, double rtol, double atol, const std::optional<CandidateAxes>& requestedAxes) {
        constexpr std::size_t dimension = 5;
        CandidateTrajectoryView view;
        if (requestedAxes) view.axes = *requestedAxes;
        view.lower.fill(std::numeric_limits<double>::infinity());
        view.upper.fill(-std::numeric_limits<double>::infinity());
        double commonScale = 0;
        const auto samples = values.size() / dimension;
        for (auto sample = firstSample; sample < samples; ++sample) {
            for (std::size_t coordinate = 0; coordinate < dimension; ++coordinate) {
                const auto value = values[sample * dimension + coordinate];
                if (!std::isfinite(value)) throw std::runtime_error("Nonfinite candidate trajectory coordinate.");
                view.lower[coordinate] = std::min(view.lower[coordinate], value);
                view.upper[coordinate] = std::max(view.upper[coordinate], value);
                commonScale = std::max(commonScale, std::abs(value));
            }
        }
        if (commonScale == 0) return view;

        // Normalize all coordinates by the same scale. Per-axis rescaling would exaggerate numerical noise.
        std::array<long double, dimension> mean{};
        std::array<std::array<long double, dimension>, dimension> centered{};
        for (auto sample = firstSample; sample < samples; ++sample) {
            std::array<long double, dimension> scaled{};
            std::array<long double, dimension> difference{};
            for (std::size_t i = 0; i < dimension; ++i) {
                scaled[i] = static_cast<long double>(values[sample * dimension + i]) / commonScale;
                difference[i] = scaled[i] - mean[i];
                mean[i] += difference[i] / (sample - firstSample + 1);
            }
            for (std::size_t i = 0; i < dimension; ++i) {
                for (auto j = i; j < dimension; ++j) {
                    centered[i][j] += difference[i] * (scaled[j] - mean[j]);
                }
            }
        }
        CandidateCovariance covariance{};
        for (std::size_t i = 0; i < dimension; ++i) {
            for (auto j = i; j < dimension; ++j) {
                covariance[i][j] = covariance[j][i] =
                    static_cast<double>(centered[i][j] / (samples - firstSample));
            }
        }
        const auto fullSpectrum = candidateCovarianceSpectrum(covariance, dimension);
        const auto fullVariance = std::accumulate(fullSpectrum.begin(), fullSpectrum.end(), 0.0);
        if (fullVariance == 0) return view;
        for (std::size_t i = 0; i < dimension; ++i) view.spectrumFractions[i] = fullSpectrum[i] / fullVariance;
        view.fullOrthogonalFraction = 1.0 - view.spectrumFractions[0];
        const auto scaledNoise = 16.0 * (rtol + atol / commonScale);
        const auto noiseFloor = std::max(1e-8 * fullVariance, scaledNoise * scaledNoise);
        view.resolvedDimensions = static_cast<std::size_t>(std::count_if(fullSpectrum.begin(), fullSpectrum.end(),
            [noiseFloor](double variance) { return variance > noiseFloor; }));

        const auto submatrix = [&](const std::array<std::size_t, 3>& axes) {
            CandidateCovariance result{};
            for (std::size_t i = 0; i < axes.size(); ++i) {
                for (std::size_t j = 0; j < axes.size(); ++j) result[i][j] = covariance[axes[i]][axes[j]];
            }
            return result;
        };
        const auto quality = [&](const std::array<double, 5>& spectrum) {
            const double first = spectrum[0] / fullVariance;
            const double second = spectrum[1] / fullVariance;
            return view.resolvedDimensions >= 2 ? first * second : first;
        };
        auto selected = submatrix(view.axes);
        auto projectedSpectrum = candidateCovarianceSpectrum(selected, view.axes.size());
        auto projectedVariance = std::accumulate(projectedSpectrum.begin(), projectedSpectrum.end(), 0.0);
        if (!requestedAxes) {
            auto bestQuality = quality(projectedSpectrum);
            for (std::size_t i = 0; i < dimension; ++i) {
                for (auto j = i + 1; j < dimension; ++j) {
                    for (auto k = j + 1; k < dimension; ++k) {
                        const CandidateAxes axes{{i, j, k}};
                        const auto target = submatrix(axes);
                        const auto spectrum = candidateCovarianceSpectrum(target, axes.size());
                        const auto variance = std::accumulate(spectrum.begin(), spectrum.end(), 0.0);
                        const auto score = quality(spectrum);
                        if (score > bestQuality + 1e-12 ||
                            (std::abs(score - bestQuality) <= 1e-12 && variance > projectedVariance + fullVariance * 1e-12)) {
                            view.axes = axes;
                            selected = target;
                            bestQuality = score;
                            projectedSpectrum = spectrum;
                            projectedVariance = variance;
                        }
                    }
                }
            }
        }
        if (projectedVariance == 0) return view;
        view.projectionOrthogonalFraction = 1.0 - projectedSpectrum[0] / projectedVariance;
        view.projectionVarianceFraction = std::clamp(projectedVariance / fullVariance, 0.0, 1.0);

        const auto weighted = [&](const std::array<double, 3>& left, const std::array<double, 3>& right) {
            double sum = 0;
            for (std::size_t i = 0; i < left.size(); ++i) {
                for (std::size_t j = 0; j < right.size(); ++j) sum += left[i] * selected[i][j] * right[j];
            }
            return sum / fullVariance;
        };
        const bool hasPlanarScreen = requestedAxes ? projectedSpectrum[1] > noiseFloor : view.resolvedDimensions >= 2;
        const auto screenQuality = [&](double azimuth, double elevation) {
            constexpr double radiansPerDegree = 0.017453292519943295;
            const auto az = azimuth * radiansPerDegree;
            const auto el = elevation * radiansPerDegree;
            const std::array<double, 3> x{{std::cos(az), std::sin(az), 0}};
            const std::array<double, 3> y{{std::sin(el) * std::sin(az), -std::sin(el) * std::cos(az), std::cos(el)}};
            const auto xx = weighted(x, x);
            const auto yy = weighted(y, y);
            const auto xy = weighted(x, y);
            const auto total = xx + yy;
            return std::pair{hasPlanarScreen ? std::max(0.0, xx * yy - xy * xy) : total, total};
        };
        auto [bestScreen, bestScreenVariance] = screenQuality(view.cameraAzimuth, view.cameraElevation);
        const auto original = bestScreen;
        double bestAzimuth = view.cameraAzimuth;
        double bestElevation = view.cameraElevation;
        // Sample oblique views so the basis can still be read for a nearly planar trajectory.
        for (int azimuth = -165; azimuth <= 165; azimuth += 30) {
            for (const int elevation : {-65, -45, -25, 10, 25, 45, 65}) {
                const auto [score, variance] = screenQuality(azimuth, elevation);
                if (score > bestScreen + 1e-12) {
                    bestScreen = score;
                    bestScreenVariance = variance;
                    bestAzimuth = azimuth;
                    bestElevation = elevation;
                }
            }
        }
        if (original < bestScreen * 0.97 && view.resolvedDimensions > 0) {
            view.cameraAzimuth = bestAzimuth;
            view.cameraElevation = bestElevation;
        } else {
            bestScreenVariance = screenQuality(view.cameraAzimuth, view.cameraElevation).second;
        }
        view.screenVarianceFraction = std::clamp(bestScreenVariance, 0.0, 1.0);
        return view;
    }

    static bool candidateFolderLabel(std::string_view name) {
        return !name.empty() && name.size() <= 48 &&
            std::all_of(name.begin(), name.end(), [](const unsigned char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '-' || c == '_';
            });
    }

    std::filesystem::path checkedCandidateDirectory(const std::filesystem::path& parent,
            const std::string& label, bool create, SourceSpan span) {
        if (!candidateFolderLabel(label)) {
            fail("R2054", "Candidate directory names require 1–48 letters, digits, hyphens or underscores.", span);
        }
        const auto directory = parent / label;
        if (create) std::filesystem::create_directory(directory);
        if (!std::filesystem::is_directory(directory) || std::filesystem::canonical(directory) != directory) {
            fail("R2054", "Candidate outputs require ordinary directories inside the current project.", span);
        }
        return directory;
    }

    static std::string candidateNumber(double value, int precision = std::numeric_limits<double>::max_digits10) {
        char buffer[128];
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value,
            std::chars_format::general, precision);
        if (!std::isfinite(value) || result.ec != std::errc{}) {
            throw std::runtime_error("Cannot serialize a nonfinite ODE case coefficient.");
        }
        return {buffer, result.ptr};
    }

    std::string candidateQuadraticWord(const language::OdeDefinition& model, SourceSpan span) {
        if (model.states.size() != 1 || model.parameters.size() != 2 ||
            model.derivatives.size() != 1 || model.states.front().type != Type::Pentarnion ||
            model.parameters[0].type != Type::Pentarnion || model.parameters[1].type != Type::Pentarnion) {
            fail("R2054", "Candidate export requires a Pentarnion state and Pentarnion A and B parameters.", span);
        }
        const auto unwrap = [](language::ExprPtr node) {
            while (node && node->kind == language::ExprKind::Group && node->children.size() == 1) {
                node = node->children.front();
            }
            return node;
        };
        const auto binary = [](const language::ExprPtr& node, std::string_view op) {
            return node && node->kind == language::ExprKind::Binary &&
                node->children.size() == 2 && node->text == op;
        };
        const auto reference = [&](const language::ExprPtr& value, const std::string& name) {
            const auto node = unwrap(value);
            return node && node->kind == language::ExprKind::Reference && node->text == name;
        };
        const auto& state = model.states.front().name;
        const auto& a = model.parameters[0].name;
        const auto& b = model.parameters[1].name;
        const auto derivative = unwrap(model.derivatives.front());
        if (!binary(derivative, "+")) fail("R2054", "Expected an ODE in the form A*p + W(B,p,p).", span);
        const auto linear = unwrap(derivative->children[0]);
        if (!binary(linear, "*") || !reference(linear->children[0], a) ||
            !reference(linear->children[1], state)) {
            fail("R2054", "Expected the linear term to be the ordered product A*p.", span);
        }
        const auto word = unwrap(derivative->children[1]);
        if (!binary(word, "*")) fail("R2054", "Expected one of the six ordered quadratic words.", span);
        const auto left = unwrap(word->children[0]);
        const auto right = unwrap(word->children[1]);
        const auto product = [&](const auto& node, const auto& x, const auto& y) {
            return binary(node, "*") && reference(node->children[0], x) && reference(node->children[1], y);
        };
        if (reference(left, b) && product(right, state, state)) return "B*(p*p)";
        if (product(left, b, state) && reference(right, state)) return "(B*p)*p";
        if (product(left, state, b) && reference(right, state)) return "(p*B)*p";
        if (reference(left, state) && product(right, b, state)) return "p*(B*p)";
        if (product(left, state, state) && reference(right, b)) return "(p*p)*B";
        if (reference(left, state) && product(right, state, b)) return "p*(p*B)";
        fail("R2054", "Expected one of the six ordered quadratic words in B and p.", span);
    }

    std::optional<Value> candidateExportCall(const Expr& expression, const std::vector<Value>& args) {
        const auto& name = expression.text;
        if (name != "newcandidaterun" && name != "exportodecandidate") return {};
        const auto span = expression.span;
        try {
            const auto root = std::filesystem::canonical(options_.dataDirectory.empty() ?
                std::filesystem::current_path() : options_.dataDirectory);
            if (name == "newcandidaterun") {
                if (args.size() != 1) fail("R2054", "Use newcandidaterun(relative_folder).", span);
                const auto baseName = candidatePathText(args.front(), span);
                const auto base = checkedCandidateDirectory(root, baseName, true, span);
                using namespace std::chrono;
                const auto stamp = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
                for (int sequence = 1; sequence <= 1000; ++sequence) {
                    const auto label = "run-" + std::to_string(stamp) + "-" + std::to_string(sequence);
                    if (std::filesystem::create_directory(base / label)) return Value(baseName + "/" + label);
                }
                fail("R2054", "Could not reserve a fresh candidate run folder.", span);
            }

            if (args.size() < 5 || args.size() > 7) {
                fail("R2054", "Use exportodecandidate(model,evidence,row,id,run_folder"
                    "[, \"flat\"[, options(width=...,height=...,trajectory_samples=...)]]).", span);
            }
            const bool flat = args.size() >= 6;
            if (flat && candidatePathText(args[5], span) != "flat") {
                fail("R2054", "The optional candidate export layout must be \"flat\".", span);
            }
            const auto plotOptions = candidatePlotOptions(args, span);
            const auto& images = plotOptions.images;
            const auto* callable = std::get_if<ModelValue>(&args[0]);
            const auto* evidence = recordFields(args[1]);
            if (!callable || !callable->definition || chaosText(evidence, "format", "", span) != "PentarnionVerification") {
                fail("R2054", "Candidate export requires its checked ODE and verification evidence.", span);
            }
            const auto output = candidatePathText(args[4], span);
            const auto separator = output.find('/');
            if (separator == std::string::npos) fail("R2054", "Create a run folder with newcandidaterun first.", span);
            const auto base = checkedCandidateDirectory(root, output.substr(0, separator), false, span);
            const auto runLabel = output.substr(separator + 1);
            if (!runLabel.starts_with("run-")) fail("R2054", "Create a run folder with newcandidaterun first.", span);
            const auto runDirectory = checkedCandidateDirectory(base, runLabel, false, span);

            const auto rowNumber = integer(args[2], span);
            const auto id = integer(args[3], span);
            const auto row = rowNumber > 0 ? static_cast<std::size_t>(rowNumber) : 0;
            const auto rows = static_cast<std::size_t>(chaosInteger(evidence, "rows", 0, 1, 2048, span));
            if (row < 1 || row > rows || id < 1) fail("R2054", "Candidate and evidence row IDs must be in range.", span);
            const auto identifier = std::to_string(id);
            const auto label = "candidate-" + std::string(identifier.size() < 6 ? 6 - identifier.size() : 0, '0') + identifier;
            const auto final = runDirectory / label;
            const auto temporary = runDirectory / (".pending-" + label);
            const std::array<std::string, 4> stagedNames{"model.p", "time-series.png", "trajectory-3d.png", "validation.json"};
            const std::array<std::string, 4> flatNames{
                label + ".p", label + "-time-series.png", label + "-trajectory-3d.png", label + "-validation.json"};
            const auto occupied = [](const std::filesystem::path& path) {
                return std::filesystem::exists(std::filesystem::symlink_status(path));
            };
            const auto used = [&] {
                return occupied(final) || std::any_of(flatNames.begin(), flatNames.end(),
                    [&](const auto& filename) { return occupied(runDirectory / filename); });
            };
            if (used() || occupied(temporary)) {
                fail("R2054", "The candidate ID is already reserved. Choose a fresh candidate ID.", span);
            }
            const auto field = [&](const auto* record, const char* key) -> const Value& {
                const auto* value = chaosOption(record, key);
                if (!value) fail("R2054", std::string("Missing candidate evidence field: ") + key, span);
                return *value;
            };
            const auto cell = [&](const auto* record, const char* key, std::size_t rowIndex,
                                  std::size_t expectedRows, std::size_t columns) {
                auto values = numericArray(field(record, key), span);
                if (values.components != 1 || values.rows != expectedRows || values.columns != columns) {
                    fail("R2054", std::string("Invalid candidate evidence field: ") + key, span);
                }
                const auto begin = values.values.begin() + static_cast<std::ptrdiff_t>((rowIndex - 1) * columns);
                return std::vector<double>(begin, begin + static_cast<std::ptrdiff_t>(columns));
            };
            const auto value = [&](const char* key) { return cell(evidence, key, row, rows, 1).front(); };
            const auto status = value("status_codes");
            const auto periodic = status == 4 && value("periodic_converged") == 1;
            const auto lyapunovAvailable = value("lyapunov_available");
            const auto chaotic = status == 10 && lyapunovAvailable == 1;
            const auto tier = value("tier_ids");
            if ((!periodic && !chaotic) || tier != static_cast<double>(chaosInteger(evidence, "tiers", 0, 1, 8, span))) {
                fail("R2054", "Only accepted periodic or chaotic candidates from the final tier may be exported.", span);
            }
            const auto largestLyapunov = value("largest_lyapunov");
            const auto* source = recordFields(field(evidence, "source_experiment"));
            if (!source || chaosText(source, "format", "", span) != "PentarnionExperiment" ||
                chaosText(source, "request_hash", "", span) != chaosText(evidence, "source_request_hash", "", span)) {
                fail("R2054", "Candidate evidence and source experiment identities do not match.", span);
            }
            const auto original = value("run_ids");
            const auto total = static_cast<std::size_t>(chaosInteger(source, "runs", 0, 1, 100000, span));
            if (original < 1 || original > total || std::trunc(original) != original) {
                fail("R2054", "The accepted candidate has an invalid original run ID.", span);
            }
            const auto run = static_cast<std::size_t>(original);
            const auto initial = cell(source, "initials", run, total, 5);
            const auto coefficients = cell(source, "parameters", run, total, 10);
            const auto gamma = cell(source, "gammas", run, total, 1).front();
            const auto word = candidateQuadraticWord(*callable->definition, span);
            const auto* settings = recordFields(field(evidence, "settings"));
            if (!settings) fail("R2054", "Candidate evidence is missing its solver settings.", span);

            const auto t0 = value("t0");
            const auto t1 = value("t1");
            const auto sampleStep = value("sample_steps");
            const auto rtol = value("rtols");
            const auto atol = value("atols");
            const auto method = chaosText(settings, "method", "", span);
            const auto jacobian = chaosText(settings, "jacobian", "", span);
            const auto maxSteps = chaosInteger(settings, "max_steps", 0, 1, 100000000, span);
            const auto maxSamples = chaosInteger(settings, "max_samples", 0, 2, 1000000, span);
            const auto maxSeconds = chaosNumber(settings, "max_seconds", 0, span);
            if (t1 <= t0 || gamma < 0 || gamma > 1 ||
                (method != "bdf" && method != "adams") ||
                (jacobian != "analytic" && jacobian != "finite_difference")) {
                fail("R2054", "Candidate evidence contains unsupported solver or algebra settings.", span);
            }
            constexpr std::size_t legacyPlotSamples = 2000;
            const auto legacyDisplayStep = std::max(sampleStep, (t1 - t0) / (legacyPlotSamples - 2));
            const DiscoveryFields replaySettings{{"method",method},{"jacobian",jacobian},
                {"t0",t0},{"t1",t1},{"sample_step",legacyDisplayStep},{"rtol",rtol},{"atol",atol},
                {"max_steps",maxSteps},{"max_samples",I(legacyPlotSamples)},{"max_seconds",maxSeconds}};
            auto replayOptions = discoverySolver(&replaySettings, span);
            replayOptions.maxRetainedCoordinates = options_.maxSolutionCoordinates;
            if (plotOptions.trajectorySamples) {
                constexpr std::size_t retainedCoordinatesPerSample = 11; // Time, five values and five slopes.
                if (plotOptions.trajectorySamples > replayOptions.maxRetainedCoordinates / retainedCoordinatesPerSample) {
                    fail("R2054", "Requested trajectory_samples exceed the retained solution coordinate budget.", span);
                }
                const auto intervals = plotOptions.trajectorySamples - 1;
                replayOptions.sampleStep = (t1 - t0) / intervals;
                replayOptions.maxSamples = plotOptions.trajectorySamples;
                replayOptions.outputTimes.reserve(plotOptions.trajectorySamples);
                replayOptions.outputTimes.push_back(t0);
                for (std::size_t index = 1; index <= intervals; ++index) {
                    const auto time = std::lerp(t0, t1, static_cast<double>(index) / intervals);
                    if (time <= replayOptions.outputTimes.back()) {
                        fail("R2054", "Requested trajectory_samples cannot be represented as distinct times.", span);
                    }
                    replayOptions.outputTimes.push_back(time);
                }
            }
            auto native = chaosOdeNativeOptions(span);
            std::size_t work = 0;
            native.chargeOperations = [&](std::size_t amount) {
                if (amount > options_.maxNativeOperations - work) {
                    throw std::runtime_error("Candidate replay exceeded the native operation budget.");
                }
                work += amount;
            };
            const ode::PreparedModel model(*callable->definition, native);
            if (model.coordinateCount() != 5 || model.parameterCount() != 10 ||
                model.key() != chaosText(source, "cache_key", "", span)) {
                fail("R2054", "The checked model does not match the candidate evidence.", span);
            }
            const auto replay = model.solve(gamma, initial, coefficients, replayOptions, native);
            if (!replay || replay->times.size() < 2 || replay->values.size() != 5 * replay->times.size()) {
                fail("R2054", "Candidate replay did not return a complete five-coordinate trajectory.", span);
            }

            const auto a = std::vector<double>(coefficients.begin(), coefficients.begin() + 5);
            const auto b = std::vector<double>(coefficients.begin() + 5, coefficients.end());
            constexpr auto& basis = candidateBasis;
            constexpr std::array<std::string_view,5> plotBasis{{"$1$","$i$","$j$","$k$","$\\ell$"}};
            const auto literal = [&](const std::vector<double>& coordinates) {
                std::string text = "(" + candidateNumber(coordinates.front()) + ")";
                for (std::size_t index = 1; index < basis.size(); ++index) {
                    text += " + (" + candidateNumber(coordinates[index]) + ")*" + std::string(basis[index]);
                }
                return text;
            };
            const auto classification = std::string(periodic ? "periodic candidate" : "chaotic candidate");
            std::string script = "% " + classification + " from the recorded verification tier.\n"
                "use_algebra(\"A_gamma\", gamma=" + candidateNumber(gamma) + ");\n\n"
                "ode candidate(t, pentarnion p; pentarnion A, pentarnion B) {\n"
                "    p' = A*p + " + word + ";\n}\n\n"
                "pentarnion a = " + literal(a) + ";\n"
                "pentarnion b = " + literal(b) + ";\n"
                "pentarnion initial = " + literal(initial) + ";\n"
                "solution result = odesolve(candidate, p=initial, A=a, B=b,\n"
                "    t0=" + candidateNumber(t0) + ", t1=" + candidateNumber(t1) +
                ", sample_step=" + candidateNumber(sampleStep) + ",\n"
                "    rtol=" + candidateNumber(rtol) + ", atol=" + candidateNumber(atol) +
                ", method=\"" + method + "\", jacobian=\"" + jacobian + "\",\n"
                "    max_steps=" + std::to_string(maxSteps) + ", max_samples=" + std::to_string(maxSamples) +
                ", max_seconds=" + candidateNumber(maxSeconds) + ");\n"
                "display(\"Saved " + classification + "\");\n";

            const double transient = chaosNumber(settings, "transient", 0, span);
            const auto first = std::lower_bound(replay->times.begin(), replay->times.end(), t0 + transient);
            const auto tailStart = std::min<std::size_t>(
                static_cast<std::size_t>(first - replay->times.begin()), replay->times.size() - 2);
            const bool fitTrajectoryView = plotOptions.automaticProjection || plotOptions.requestedAxes.has_value();
            const auto view = fitTrajectoryView ?
                candidateTrajectoryView(replay->values, tailStart, rtol, atol, plotOptions.requestedAxes) :
                CandidateTrajectoryView{};
            const auto description = label + " | " + classification + " | " + word;
            plotting::NativePanel timeSeries;
            timeSeries.title = "Five-coordinate time series";
            timeSeries.xLabel = images.mathTypography ? "Time ($t$)" : "time";
            timeSeries.yLabel = images.mathTypography ? "Coefficient" : "coefficient";
            timeSeries.caption = "Post-transient interval";
            timeSeries.context = description;

            plotting::NativePanel trajectory;
            trajectory.dimensions = 3;
            trajectory.title = "Three-dimensional trajectory";
            if (plotOptions.showLyapunov) {
                // Keep the value in the heading even when compact rendering omits captions.
                trajectory.title = images.width >= 360 ? "3D trajectory | " : "";
                if (lyapunovAvailable == 1 && std::isfinite(largestLyapunov)) {
                    const bool math = images.mathTypography && plotting::vectorPlotAvailable(options_.numericModuleDirectory);
                    trajectory.title += math ? "Finite-time $\\lambda_{\\mathrm{max}}$ = " : "FTLE max = ";
                    trajectory.title += candidateNumber(largestLyapunov == 0 ? 0.0 : largestLyapunov, 6);
                } else {
                    trajectory.title += "Lyapunov unavailable";
                }
            }
            const auto& axisLabels = images.mathTypography ? plotBasis : basis;
            trajectory.xLabel = axisLabels[view.axes[0]];
            trajectory.yLabel = axisLabels[view.axes[1]];
            trajectory.zLabel = axisLabels[view.axes[2]];
            trajectory.caption = images.mathTypography ? "Post-transient $(" : "Post-transient (";
            for (std::size_t axis = 0; axis < view.axes.size(); ++axis) {
                if (axis) trajectory.caption += ", ";
                const auto text = axisLabels[view.axes[axis]];
                trajectory.caption += images.mathTypography ? text.substr(1, text.size() - 2) : text;
            }
            trajectory.caption += images.mathTypography ? ")$ projection" : ") projection";
            trajectory.context = description;
            if (images.mathTypography) {
                timeSeries.style.fontFamily = "serif";
                trajectory.style.fontFamily = "serif";
                trajectory.style.legendVisible = false;
            }
            if (fitTrajectoryView) {
                trajectory.style.equalUnits = true;
                trajectory.cameraAzimuth = view.cameraAzimuth;
                trajectory.cameraElevation = view.cameraElevation;
                if (view.resolvedDimensions == 0) trajectory.caption += " | Motion at numerical tolerance";
                if (view.resolvedDimensions == 1) trajectory.caption += " | Nearly linear in five coordinates";
                long double widest = 0;
                for (const auto coordinate : view.axes) {
                    const auto halfWidth = view.upper[coordinate] * 0.5L - view.lower[coordinate] * 0.5L;
                    widest = std::max(widest, halfWidth);
                }
                for (std::size_t axis = 0; axis < view.axes.size(); ++axis) {
                    const auto coordinate = view.axes[axis];
                    const auto center = view.upper[coordinate] * 0.5L + view.lower[coordinate] * 0.5L;
                    const auto fallback = std::max(widest * 0.12L, 16.0L * (rtol * std::abs(center) + atol));
                    const auto halfWidth = view.upper[coordinate] * 0.5L - view.lower[coordinate] * 0.5L;
                    if (halfWidth < fallback) {
                        const auto low = static_cast<double>(center - fallback);
                        const auto high = static_cast<double>(center + fallback);
                        if (std::isfinite(low) && std::isfinite(high) && low < high) {
                            trajectory.style.limits[axis] = AxisLimits{low, high};
                        }
                    }
                }
            }
            PlotCurve path;
            path.label = images.mathTypography ? "Post-transient trajectory" : "post-transient trajectory";
            const auto tailSamples = replay->times.size() - tailStart;
            path.points.reserve(tailSamples);
            for (std::size_t column = 0; column < basis.size(); ++column) {
                PlotCurve curve;
                curve.label = images.mathTypography ? plotBasis[column] : basis[column];
                curve.points.reserve(std::min(tailSamples, legacyPlotSamples));
                const auto sample = [&](std::size_t index) { return replay->values[index * 5 + column]; };
                const auto append = [&](std::size_t index) {
                    curve.points.push_back({replay->times[index], sample(index), 0});
                };
                if (tailSamples <= legacyPlotSamples) {
                    for (auto index = tailStart; index < replay->times.size(); ++index) append(index);
                } else {
                    // Preserve peaks in the five time-series traces while bounding plotted points.
                    constexpr auto buckets = (legacyPlotSamples - 2) / 2;
                    append(tailStart);
                    for (std::size_t bucket = 0; bucket < buckets; ++bucket) {
                        const auto start = tailStart + 1 + bucket * (tailSamples - 2) / buckets;
                        const auto end = tailStart + 1 + (bucket + 1) * (tailSamples - 2) / buckets;
                        auto low = start;
                        auto high = start;
                        for (auto index = start + 1; index < end; ++index) {
                            if (sample(index) < sample(low)) low = index;
                            if (sample(index) > sample(high)) high = index;
                        }
                        append(std::min(low, high));
                        if (low != high) append(std::max(low, high));
                    }
                    append(replay->times.size() - 1);
                }
                timeSeries.curves.push_back(std::move(curve));
            }
            for (auto k = tailStart; k < replay->times.size(); ++k) {
                path.points.push_back({replay->values[k * 5 + view.axes[0]], replay->values[k * 5 + view.axes[1]],
                    replay->values[k * 5 + view.axes[2]]});
            }
            trajectory.curves.push_back(std::move(path));

            nlohmann::json metadata{
                {"format","PentarnionODECandidate"},{"version",1},{"candidate_id",id},
                {"verification_row",row},{"original_run",run},{"tier",tier},{"classification",classification},
                {"quadratic_word",word},{"algebra","A_gamma_v1"},{"gamma",gamma},{"A",a},{"B",b},{"initial",initial},
                {"experiment_hash",chaosText(source,"request_hash","",span)},{"cache_key",model.key()},
                {"solver",{{"method",method},{"jacobian",jacobian},{"t0",t0},{"t1",t1},{"sample_step",sampleStep},
                    {"rtol",rtol},{"atol",atol},{"max_steps",maxSteps},{"max_samples",maxSamples},{"max_seconds",maxSeconds}}},
                {"period",value("periods")},{"closure_residual",value("closure_residuals")},
                {"largest_lyapunov",largestLyapunov},{"largest_lyapunov_available",lyapunovAvailable},
                {"reference_exponents",cell(evidence,"reference_exponents",row,rows,5)},
                {"exponents",cell(evidence,"exponents",row,rows,5)},
                {"floquet_moduli",cell(evidence,"floquet_moduli",row,rows,5)},
                {"plot_display_step",replayOptions.sampleStep},{"post_transient_start",replay->times[tailStart]},
                {"plot_projection",{basis[view.axes[0]],basis[view.axes[1]],basis[view.axes[2]]}},
                {"notice","Finite-time numerical evidence. The plots replay the original initial condition."}};
            if (fitTrajectoryView) {
                metadata["trajectory_geometry"] = {
                    {"full_orthogonal_fraction",view.fullOrthogonalFraction},
                    {"projection_orthogonal_fraction",view.projectionOrthogonalFraction},
                    {"full_variance_fractions",view.spectrumFractions},
                    {"full_resolved_dimensions",view.resolvedDimensions},
                    {"projection_variance_fraction",view.projectionVarianceFraction},
                    {"screen_variance_fraction",view.screenVarianceFraction},
                    {"camera_azimuth",view.cameraAzimuth},{"camera_elevation",view.cameraElevation},
                    {"equal_units",true}};
            }
            if (chaosInteger(settings, "chaos_search", 0, 0, 1, span) == 1) {
                metadata["chaos_validation"] = {
                    {"persistent_lyapunov",value("persistent_lyapunov")},
                    {"minimum_positive",chaosNumber(settings,"minimum_positive",0,span)},
                    {"shooting_period",value("shooting_periods")},
                    {"shooting_seed_distance",value("shooting_seed_distances")},
                    {"shooting_matches_trajectory",value("shooting_matches_trajectory")==1}};
                if (chaosOption(source, "stretch_available") &&
                    cell(source,"stretch_available",run,total,1).front()==1) {
                    metadata["chaos_screen"] = {
                        {"minimum_window_exponent",cell(source,"stretch_scores",run,total,1).front()},
                        {"average_exponent",cell(source,"stretch_exponents",run,total,1).front()},
                        {"positive_windows",cell(source,"stretch_positive_windows",run,total,1).front()}};
                }
            }
            if (images.compress) {
                metadata["plot_image"] = {
                    {"width",images.width},{"height",images.height},{"compression","lossless"}};
                metadata["plot_sampling"] = {
                    {"replay_samples",replay->times.size()},{"trajectory_points",tailSamples},
                    {"time_series_points_per_coordinate",nlohmann::json::array()}};
                auto& counts = metadata["plot_sampling"]["time_series_points_per_coordinate"];
                for (const auto& curve : timeSeries.curves) counts.push_back(curve.points.size());
            }
            if (!std::filesystem::create_directory(temporary)) {
                fail("R2054", "The candidate ID is already reserved. Choose a fresh candidate ID.", span);
            }
            struct RemoveStaging {
                const std::filesystem::path& directory;
                const std::array<std::string, 4>& names;
                bool active = true;
                ~RemoveStaging() {
                    if (!active) return;
                    std::error_code ignored;
                    for (const auto& name : names) std::filesystem::remove(directory / name, ignored);
                    std::filesystem::remove(directory, ignored);
                }
            } removeStaging{temporary, stagedNames};
            if (used()) fail("R2054", "The candidate ID is already reserved. Choose a fresh candidate ID.", span);
            plotting::writePng({timeSeries}, temporary / stagedNames[1], images, options_.numericModuleDirectory);
            plotting::writePng({trajectory}, temporary / stagedNames[2], images, options_.numericModuleDirectory);
            dataio::writeBytesAtomic(temporary / stagedNames[0], script, dataOptions());
            dataio::writeBytesAtomic(temporary / stagedNames[3], metadata.dump(2) + "\n", dataOptions());
            if (!flat) {
                std::filesystem::rename(temporary, final);
                removeStaging.active = false;
                return Value(output + "/" + label);
            }

            // Publish complete files without replacing any existing output.
            // Keep the staged links until the validation metadata is published last.
            std::size_t published = 0;
            try {
                for (; published < flatNames.size(); ++published) {
                    if (options_.cancellation && options_.cancellation->load(std::memory_order_relaxed))
                        fail("R1006", "Candidate export cancelled.", span);
                    std::filesystem::create_hard_link(temporary / stagedNames[published], runDirectory / flatNames[published]);
                }
            } catch (...) {
                for (std::size_t index = 0; index < published; ++index) {
                    std::error_code ignored;
                    const auto destination = runDirectory / flatNames[index];
                    if (std::filesystem::equivalent(temporary / stagedNames[index], destination, ignored) && !ignored)
                        std::filesystem::remove(destination, ignored);
                }
                throw;
            }
            return Value(output + "/" + flatNames.front());
        } catch (const Failure&) {
            throw;
        } catch (const std::exception& error) {
            fail(options_.cancellation && options_.cancellation->load() ? "R1006" : "R2054", error.what(), span);
        }
    }
