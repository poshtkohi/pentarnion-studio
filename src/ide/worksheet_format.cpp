#include "worksheet_format.hpp"
#include "worksheet_math_grid.hpp"
#include "language/lexer.hpp"
#include "algebra/scalar_elementary.hpp"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <limits>
#include <cmath>
#include <set>
#include <stdexcept>
#include <tuple>

namespace penta::worksheet {

bool RecordedJob::operator==(const RecordedJob& other) const {
    const auto metadata=[](const RecordedJob& value) {
        return std::tie(value.id,value.worksheetId,value.session,value.document,value.cell,value.revision,
            value.state,value.sourceIdentity,value.sourceHash,value.result,value.error,value.worksheetInputHash,value.elapsedSeconds,
            value.workers,value.telemetry);
    };
    return metadata(*this)==metadata(other) &&
        (typedResult==other.typedResult || (typedResult && other.typedResult && *typedResult==*other.typedResult));
}

void trimTypedJobHistory(std::vector<RecordedJob>& jobs) {
    std::size_t remaining=maxTypedJobHistoryBytes;
    for (auto job=jobs.rbegin();job!=jobs.rend();++job) if(job->typedResult) {
        const auto size=job->typedResult->size();
        if(job->state!="completed" || size>maxJobTypedResultBytes || size>remaining)
            job->typedResult.reset();
        else
            remaining-=size;
    }
}

std::size_t mathFunctionArity(std::string_view kind) {
    if (kind == "atan2" || kind == "hypot") return 2;
    if (algebra::scalar_math::hasRealUnary(kind) || kind == "conj" || kind == "arg" ||
        kind == "realpart" || kind == "imagpart" || kind == "evalf") return 1;
    return 0;
}

namespace {
using Json = nlohmann::json;
constexpr auto format = "PentarnionStudioWorksheet";
#include "worksheet_math_format.inc"

bool safeId(std::string_view id) {
    return !id.empty() && id.size() <= 64 && std::all_of(id.begin(), id.end(), [](char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') || ch == '-' || ch == '_';
    });
}

#include "worksheet_control_codec.inc"

using UnicodeNames = std::set<std::string, std::less<>>;

bool containsNonAscii(std::string_view text) {
    return std::any_of(text.begin(), text.end(), [](unsigned char byte) { return byte >= 0x80; });
}

void collectUnicodeNames(std::string_view source, UnicodeNames& names) {
    if (!containsNonAscii(source)) return;
    for (const auto& token : language::lex(source).tokens) {
        if (token.kind != language::TokenKind::Identifier) continue;
        const auto name = source.substr(token.span.offset, token.span.length);
        if (containsNonAscii(name)) names.insert(std::string(name));
    }
}

void collectUnicodeCodeNames(const MathNode& input, UnicodeNames& names) {
    if (input.kind == "code-lines" && input.children.size() >= 2)
        for (auto line = input.children.begin(); line != input.children.end() - 1; ++line)
            collectUnicodeNames(line->text, names);
}

bool usesUnicodeNames(const MathNode& input, const UnicodeNames& available) {
    if (available.empty()) return false;
    const auto& body = input.kind == "code-lines" ? input.children.back() : input;
    UnicodeNames required;
    collectUnicodeNames(projectMathInput(body), required);
    return !required.empty() && std::ranges::all_of(required,
        [&](const auto& name) { return available.contains(name); });
}

bool validHash(std::string_view hash) {
    return hash.size() == 64 && std::all_of(hash.begin(), hash.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    });
}

bool validGamma(double gamma) {
    return std::isfinite(gamma) && gamma >= 0 && gamma <= 1;
}

void validate(const Worksheet& doc) {
    if (!safeId(doc.id) || doc.language != "0.2" || !safeId(doc.algebra) ||
        !validGamma(doc.gamma) || doc.cells.size() > maxCells)
        throw std::runtime_error("Unsupported worksheet identity, language, settings, or cell count.");
    std::set<std::string> ids;
    for (const auto& cell : doc.cells) {
        if (!safeId(cell.id) || !ids.insert(cell.id).second || cell.source.size() > maxCellBytes ||
            cell.source.find('\0') != std::string::npos || cell.source.find("\xEF\xBF\xBC") != std::string::npos)
            throw std::runtime_error("Worksheet cells must have unique IDs and at most 256 KiB of text.");
        if (cell.math && (cell.kind != CellKind::Code || cell.source != mathSource(*cell.math, cell.legacyMathNames)))
            throw std::runtime_error("Graphical math and generated worksheet source differ.");
        const auto& h = cell.history;
        if (h.sourceHash.empty()) continue;
        if (!validHash(h.sourceHash) || h.execution == 0 || !safeId(h.algebra) ||
            !validGamma(h.gamma) || h.dependencies.size() > 128 ||
            (h.status != "completed" && h.status != "run individually" && h.status != "failed" &&
             h.status != "cancelled" && h.status != "stale"))
            throw std::runtime_error("Invalid worksheet execution history.");
        for (const auto& d : h.dependencies)
            if (d.path.empty() || d.path.size() > 4096 || d.path.find('\0') != std::string::npos || !validHash(d.hash))
                throw std::runtime_error("Invalid worksheet dependency history.");
    }
}
} // namespace

std::string mathSource(const MathNode& input, bool legacyNames) {
    std::size_t count = 0;
    checkMathNode(input, 0, count);
    return projectMathInput(input, true, true, legacyNames);
}

bool hasUnicodeCodeNames(const MathNode& input) {
    UnicodeNames names;
    collectUnicodeCodeNames(input, names);
    return usesUnicodeNames(input, names);
}

std::string encodeMathInput(const MathNode& input) {
    std::size_t count = 0;
    checkMathNode(input, 0, count);
    return writeMathNode(input).dump();
}

MathNode decodeMathInput(std::string_view utf8) {
    if (utf8.size() > 64 * 1024) throw std::runtime_error("Graphical equation data is too large.");
    std::size_t count = 0;
    const auto json = Json::parse(utf8.begin(), utf8.end(), [](int depth, Json::parse_event_t, Json&) {
        if (depth > 14) throw std::runtime_error("Graphical equation nesting exceeds its limit.");
        return true;
    });
    return readMathNode(json, 0, count);
}

static bool validPlotRecording(std::string_view value) {
    if(value.empty()||value.size()>4*((maxRecordedPlotBytes+2)/3)||value.size()%4!=0)return false;
    const auto end=value.find('=');
    const auto content=value.substr(0,end);
    if(!content.starts_with("iVBORw0KGgo")||!std::all_of(content.begin(),content.end(),[](char c){
        return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='+'||c=='/';
    }))return false;
    if(end==std::string_view::npos)return true;
    const auto padding=value.substr(end);
    return padding=="="||padding=="==";
}

std::string encodeRecordedOutput(const RecordedOutput& output) {
    if(!validHash(output.contextHash)||(output.events.empty()&&output.plotPng.empty())||output.events.size()>96||
       (!output.plotPng.empty()&&!validPlotRecording(output.plotPng)))
        throw std::runtime_error("Invalid worksheet output recording.");
    auto events=Json::array();
    for(const auto& event:output.events) {
        if(event.views.size()>24)throw std::runtime_error("Worksheet recording contains too many result details.");
        auto views=Json::array();
        for(const auto& view:event.views)
            views.push_back({{"title",view.title},{"text",view.text},{"source",view.source},{"latex",view.latex}});
        Json result={{"math",event.mathematical},{"text",event.text},{"source",event.source},
            {"latex",event.latex},{"label",event.label},{"views",std::move(views)}};
        if(event.mathematical&&!event.numericApproximation.empty())
            result["numeric"]={{"text",event.numericApproximation},{"latex",event.numericApproximationLatex},
                {"shown",event.numericApproximationShown}};
        events.push_back(std::move(result));
    }
    Json record={{"version",1},{"context",output.contextHash},{"events",std::move(events)}};
    if(!output.plotPng.empty())record["plot_png"]=output.plotPng;
    const auto encoded=record.dump();
    if(encoded.size()>maxRecordedOutputBytes)
        throw std::runtime_error("Worksheet output exceeds the recording size limit.");
    return encoded;
}

static RecordedOutput decodeRecordedOutput(std::string_view source) {
    if(source.size()>maxRecordedOutputBytes)
        throw std::runtime_error("Worksheet output exceeds the recording size limit.");
    const auto record=Json::parse(source.begin(),source.end(),[](int depth,Json::parse_event_t,Json&){
        if(depth>10)throw std::runtime_error("Invalid worksheet output nesting.");
        return true;
    });
    if(record.at("version")!=1)throw std::runtime_error("Unknown worksheet output recording version.");
    RecordedOutput output;
    output.contextHash=record.at("context").get<std::string>();
    const auto& events=record.at("events");
    if(const auto plot=record.find("plot_png");plot!=record.end()){
        output.plotPng=plot->get<std::string>();
        if(!validPlotRecording(output.plotPng))throw std::runtime_error("Invalid recorded worksheet plot.");
    }
    if(!validHash(output.contextHash)||!events.is_array()||
       (events.empty()&&output.plotPng.empty())||events.size()>96)
        throw std::runtime_error("Invalid worksheet output recording.");
    const auto text=[](const auto& item,const char* field) {
        auto value=item.at(field).template get<std::string>();
        if(value.find('\0')!=std::string::npos)throw std::runtime_error("Invalid worksheet output text.");
        return value;
    };
    for(const auto& event:events) {
        RecordedEvent item{event.at("math").get<bool>(),text(event,"text"),text(event,"source"),
            text(event,"latex"),text(event,"label"),{}};
        const auto& views=event.at("views");
        if(!views.is_array()||views.size()>24)throw std::runtime_error("Invalid worksheet output details.");
        for(const auto& view:views)
            item.views.push_back({text(view,"title"),text(view,"text"),text(view,"source"),text(view,"latex")});
        if(const auto numeric=event.find("numeric");item.mathematical&&numeric!=event.end()) {
            try {
                auto approximation=text(*numeric,"text");
                auto latex=text(*numeric,"latex");
                const bool shown=numeric->at("shown").get<bool>();
                if(!approximation.empty()&&approximation.size()<=4096&&latex.size()<=4096) {
                    item.numericApproximation=std::move(approximation);
                    item.numericApproximationLatex=std::move(latex);
                    item.numericApproximationShown=shown;
                }
            } catch(const std::exception&) {
                // Preserve the exact recording when its optional approximation is invalid.
            }
        }
        output.events.push_back(std::move(item));
    }
    return output;
}

static ViewState decodeViewState(const Json& raw) {
    ViewState state;
    state.symbolsVisible=raw.at("symbols_visible").get<bool>();
    const auto& expanded=raw.at("expanded_symbols");
    if(!expanded.is_array()||expanded.size()>32)
        throw std::runtime_error("Invalid worksheet symbol sections.");
    state.expandedSymbols=expanded.get<std::vector<std::string>>();
    if(!std::all_of(state.expandedSymbols.begin(),state.expandedSymbols.end(),safeId))
        throw std::runtime_error("Invalid worksheet symbol section ID.");
    state.activeCell=raw.at("active_cell").get<std::string>();
    if(!state.activeCell.empty()&&!safeId(state.activeCell))
        throw std::runtime_error("Invalid worksheet view cell ID.");
    const auto position=[&raw](const char* field,int limit) {
        const auto& value=raw.at(field);
        if(!value.is_number_unsigned()||value.get<std::uint64_t>()>static_cast<std::uint64_t>(limit))
            throw std::runtime_error("Invalid worksheet view position.");
        return value.get<int>();
    };
    state.cursorOffset=position("cursor_offset",static_cast<int>(maxCellBytes));
    state.verticalScroll=position("vertical_scroll",std::numeric_limits<int>::max());
    return state;
}

static bool validRecordedJob(const RecordedJob& job, std::string_view owner) {
    const bool idParts = !job.session.empty() && job.session.size() <= 128 &&
        std::ranges::all_of(job.session, [](unsigned char ch) {
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                   (ch >= '0' && ch <= '9') || ch == '/' || ch == '-' || ch == '_';
        }) && safeId(job.document) && safeId(job.cell);
    const bool revision = !job.revision.empty() && job.revision.size() <= 20 &&
        std::ranges::all_of(job.revision, [](char ch) { return ch >= '0' && ch <= '9'; });
    const bool terminal = job.state == "completed" || job.state == "failed" ||
        job.state == "cancelled" || job.state == "interrupted";
    return job.id && job.worksheetId == owner && idParts && revision && terminal &&
        (job.sourceHash.empty() || validHash(job.sourceHash)) &&
        (job.worksheetInputHash.empty() || validHash(job.worksheetInputHash)) &&
        job.sourceIdentity.size() <= maxJobIdentityBytes &&
        job.result.size() <= maxJobDisplayBytes && job.error.size() <= maxJobDisplayBytes &&
        std::isfinite(job.elapsedSeconds) && job.elapsedSeconds >= 0 && job.workers <= 256 &&
        (job.state != "interrupted" || (job.result.empty() && job.error.empty()));
}

static bool validTypedJobEnvelope(std::string_view bytes) {
    if(bytes.empty() || bytes.size()>maxJobTypedResultBytes)return false;
    try {
        const auto payload=Json::parse(bytes.begin(),bytes.end(),[](int depth,Json::parse_event_t,Json&) {
            if(depth>31)throw std::runtime_error("Invalid archived result nesting.");
            return true;
        });
        if(!payload.is_object() || payload.size()!=5 || payload.at("format")!="PentarnionWorkspace" ||
           !payload.at("version").is_number_integer() || payload.at("version")!=1 ||
           !safeId(payload.at("algebra").get_ref<const std::string&>()) ||
           !payload.at("gamma").is_number() || !validGamma(payload.at("gamma").get<double>()))
            return false;
        const auto& variables=payload.at("variables");
        return variables.is_object() && variables.size()==1 && variables.at("job_result").is_object();
    } catch(const std::exception&) {
        return false;
    }
}

static RecordedJob decodeRecordedJob(const Json& data) {
    RecordedJob job;
    if (!data.at("id").is_number_unsigned() || !data.at("workers").is_number_unsigned())
        throw std::runtime_error("Invalid worksheet job identity or worker count.");
    job.id = data.at("id").get<std::uint64_t>();
    job.worksheetId = data.at("worksheet_id").get<std::string>();
    job.session = data.at("session").get<std::string>();
    job.document = data.at("document").get<std::string>();
    job.cell = data.at("cell").get<std::string>();
    job.revision = data.at("revision").get<std::string>();
    job.state = data.at("state").get<std::string>();
    job.sourceIdentity = data.at("source_identity").get<std::string>();
    job.sourceHash = data.at("source_hash").get<std::string>();
    if(const auto inputHash=data.find("worksheet_input_hash");inputHash!=data.end()&&inputHash->is_string())
        job.worksheetInputHash=inputHash->get<std::string>();
    job.result = data.at("result").get<std::string>();
    job.error = data.at("error").get<std::string>();
    job.elapsedSeconds = data.at("elapsed_seconds").get<double>();
    job.workers = data.at("workers").get<std::size_t>();
    if (job.state=="completed") {
        if (const auto payload=data.find("typed_result");payload!=data.end()&&payload->is_string()) {
            const auto& text=payload->get_ref<const std::string&>();
            if(validTypedJobEnvelope(text)) job.typedResult=std::make_shared<const std::string>(text);
        }
    }
    if (job.state!="interrupted") try {
        if (const auto stats=data.find("telemetry");stats!=data.end()&&stats->is_object()) {
            const auto metric=[&](const char* key) {
                const auto count=stats->find(key);
                if(count==stats->end())return std::uint64_t{0};
                if(!count->is_number_unsigned())throw std::runtime_error("Invalid recorded job metrics.");
                return count->get<std::uint64_t>();
            };
            const auto duration=[&](const char* key) {
                const auto seconds=stats->value(key,0.0);
                if(!std::isfinite(seconds)||seconds<0)throw std::runtime_error("Invalid recorded job duration.");
                return seconds;
            };
            const RecordedJobTelemetry telemetry{metric("operations"),metric("work_items_total"),
                metric("work_items_succeeded"),metric("peak_retained_bytes"),metric("work_items_failed"),
                metric("work_items_cancelled"),metric("result_queue_high_water"),metric("workers_requested"),
                metric("workers_granted"),metric("workers_peak"),metric("native_operations"),
                duration("compilation_seconds"),duration("task_wait_seconds"),duration("result_queue_wait_seconds")};
            const auto total=telemetry.workItemsTotal;
            if(telemetry.workItemsSucceeded<=total&&
                telemetry.workItemsFailed<=total-telemetry.workItemsSucceeded&&
                telemetry.workItemsCancelled<=total-telemetry.workItemsSucceeded-telemetry.workItemsFailed&&
                telemetry.workersPeak<=telemetry.workersGranted)
                job.telemetry=telemetry;
        }
    } catch(const std::exception&) { /* Older and malformed optional metrics are ignored. */ }
    return job;
}

static Json encodeRecordedJob(const RecordedJob& job) {
    Json raw={{"id",job.id},{"worksheet_id",job.worksheetId},{"session",job.session},
        {"document",job.document},{"cell",job.cell},{"revision",job.revision},{"state",job.state},
        {"source_identity",job.sourceIdentity},{"source_hash",job.sourceHash},
        {"result",job.result},{"error",job.error},{"elapsed_seconds",job.elapsedSeconds},{"workers",job.workers}};
    if(!job.worksheetInputHash.empty())raw["worksheet_input_hash"]=job.worksheetInputHash;
    if(job.state=="completed"&&job.typedResult&&validTypedJobEnvelope(*job.typedResult))
        raw["typed_result"]=*job.typedResult;
    if(job.state!="interrupted"&&job.telemetry) {
        const auto& stats=*job.telemetry;
        raw["telemetry"]={{"operations",stats.operations},{"work_items_total",stats.workItemsTotal},
            {"work_items_succeeded",stats.workItemsSucceeded},{"peak_retained_bytes",stats.peakRetainedBytes},
            {"work_items_failed",stats.workItemsFailed},{"work_items_cancelled",stats.workItemsCancelled},
            {"result_queue_high_water",stats.resultQueueHighWater},{"workers_requested",stats.workersRequested},
            {"workers_granted",stats.workersGranted},{"workers_peak",stats.workersPeak},
            {"native_operations",stats.nativeOperations},{"compilation_seconds",stats.compilationSeconds},
            {"task_wait_seconds",stats.taskWaitSeconds},{"result_queue_wait_seconds",stats.resultQueueWaitSeconds}};
    }
    return raw;
}

Worksheet decode(std::string_view utf8) {
    if (utf8.size() > maxFileBytes) throw std::runtime_error("Worksheet exceeds the 4 MiB input limit.");
    const auto root = Json::parse(utf8.begin(), utf8.end(), [](int depth, Json::parse_event_t, Json&) {
        if (depth > 16) throw std::runtime_error("Worksheet JSON nesting exceeds 16 levels.");
        return true;
    });
    if (!root.is_object() || root.value("format", "") != format || !root.at("version").is_number_integer() ||
        root.at("version") != 1)
        throw std::runtime_error("Unsupported worksheet format or version.");
    Worksheet doc;
    doc.id = root.at("id").get<std::string>();
    doc.language = root.at("language").get<std::string>();
    const auto& settings = root.at("settings");
    doc.algebra = settings.at("algebra").get<std::string>();
    doc.gamma = settings.at("gamma").get<double>();
    if(const auto view=root.find("view_state");view!=root.end()) {
        try {doc.viewState=decodeViewState(*view);}
        catch(const std::exception&) { /* Optional malformed view metadata never prevents opening source. */ }
    }
    if (const auto recorded=root.find("background_jobs");recorded!=root.end() &&
        recorded->is_object() && recorded->contains("version") && recorded->at("version")==1 &&
        recorded->contains("entries")) {
        const auto& jobs=recorded->at("entries");
        if(jobs.is_array()&&jobs.size()<=maxRecordedJobs)
            for(const auto& raw:jobs)try {
                auto job=decodeRecordedJob(raw);
                if(validRecordedJob(job,doc.id)&&
                   std::ranges::none_of(doc.backgroundJobs,[&](const auto& existing) {
                       return existing.id==job.id&&existing.session==job.session&&existing.document==job.document;
                   }))doc.backgroundJobs.push_back(std::move(job));
            } catch(const std::exception&) { /* Optional records cannot prevent opening source. */ }
        trimTypedJobHistory(doc.backgroundJobs);
    }
    const auto& cells = root.at("cells");
    if (!cells.is_array() || cells.size() > maxCells) throw std::runtime_error("Invalid worksheet cell array.");
    std::size_t recordedBytes=0;
    UnicodeNames unicodeCodeNames;
    for (const auto& raw : cells) {
        Cell cell;
        cell.id = raw.at("id").get<std::string>();
        cell.source = raw.at("source").get<std::string>();
        const auto kind = raw.at("kind").get<std::string>();
        if (kind == "narrative") cell.kind = CellKind::Narrative;
        else if (kind != "code") throw std::runtime_error("Unknown worksheet cell kind.");
        if (const auto math = raw.find("math"); math != raw.end()) {
            std::size_t count = 0;
            cell.math = readMathNode(*math, 0, count);
        }
        if (const auto h = raw.find("history"); h != raw.end()) {
            auto& history = cell.history;
            history.sourceHash = h->at("sourceHash").get<std::string>();
            history.status = h->at("status").get<std::string>();
            history.algebra = h->at("algebra").get<std::string>();
            history.gamma = h->at("gamma").get<double>();
            if (!h->at("execution").is_number_unsigned()) throw std::runtime_error("Invalid worksheet execution count.");
            history.execution = h->at("execution").get<std::size_t>();
            const auto& deps = h->at("dependencies");
            if (!deps.is_array() || deps.size() > 128) throw std::runtime_error("Invalid worksheet dependency history.");
            for (const auto& d : deps)
                history.dependencies.push_back({d.at("path").get<std::string>(), d.at("hash").get<std::string>()});
        }
        if(const auto cached=raw.find("recorded_output");cached!=raw.end()) {
            try {
                const auto& encoded=cached->get_ref<const std::string&>();
                if(cell.history.execution==0||cell.kind!=CellKind::Code||
                   encoded.size()>maxRecordedWorksheetBytes-recordedBytes)
                    throw std::runtime_error("The worksheet output recording exceeds its budget.");
                cell.recorded=decodeRecordedOutput(encoded);
                recordedBytes+=encoded.size();
            } catch(const std::exception&) {
                ++doc.ignoredRecordings;
            }
        }
        if (cell.kind == CellKind::Code) {
            if (cell.math) collectUnicodeCodeNames(*cell.math, unicodeCodeNames);
            else collectUnicodeNames(cell.source, unicodeCodeNames);
        }
        if (cell.math) {
            const auto canonical = mathSource(*cell.math);
            cell.legacyMathNames = raw.value("legacy_math_names", false);
            if (cell.source != canonical || cell.legacyMathNames) {
                const auto legacyNamesSource = mathSource(*cell.math, true);
                const bool earliestProjection = legacyMathInput(*cell.math) &&
                    cell.source == projectMathInput(*cell.math, false, false);
                const bool earlierNames = earliestProjection || cell.source == legacyNamesSource ||
                    cell.source == projectMathInput(*cell.math, true, false, true);
                // Older worksheet trees used Greek glyphs as aliases for ASCII
                // names. Keep them if the worksheet did not use Unicode names
                // in raw code (which earlier versions could not evaluate).
                cell.legacyMathNames |= earlierNames && legacyNamesSource != canonical &&
                    !usesUnicodeNames(*cell.math, unicodeCodeNames);
                const auto& projected = cell.legacyMathNames ? legacyNamesSource : canonical;
                if (cell.source != projected && (earlierNames ||
                    cell.source == projectMathInput(*cell.math, true, false))) {
                    cell.source = projected;
                    if (cell.history.execution) cell.history.status = "stale";
                }
            }
        }
        doc.cells.push_back(std::move(cell));
    }
    validate(doc);
    readControlMetadata(root,doc);
    return doc;
}

std::string encode(const Worksheet& doc) {
    validate(doc);
    auto cells = Json::array();
    for (const auto& cell : doc.cells) {
        Json value{{"id", cell.id}, {"kind", cell.kind == CellKind::Code ? "code" : "narrative"}, {"source", cell.source}};
        if (cell.math) value["math"] = writeMathNode(*cell.math);
        if (cell.math && cell.legacyMathNames) value["legacy_math_names"] = true;
        const auto& h = cell.history;
        if (!h.sourceHash.empty()) {
            auto deps = Json::array();
            for (const auto& d : h.dependencies) deps.push_back({{"path", d.path}, {"hash", d.hash}});
            value["history"] = {{"sourceHash", h.sourceHash}, {"status", h.status}, {"algebra", h.algebra},
                                {"gamma", h.gamma}, {"execution", h.execution}, {"dependencies", std::move(deps)}};
        }
        if(cell.recorded)value["recorded_output"]=encodeRecordedOutput(*cell.recorded);
        cells.push_back(std::move(value));
    }
    Json root={{"format",format},{"version",1},{"id",doc.id},{"language",doc.language},
        {"settings",{{"algebra",doc.algebra},{"gamma",doc.gamma}}},{"cells",std::move(cells)}};
    if(doc.viewState) {
        const auto& state=*doc.viewState;
        root["view_state"]={{"symbols_visible",state.symbolsVisible},{"expanded_symbols",state.expandedSymbols},
            {"active_cell",state.activeCell},{"cursor_offset",state.cursorOffset},{"vertical_scroll",state.verticalScroll}};
    }
    if(!doc.backgroundJobs.empty()) {
        if(doc.backgroundJobs.size()>maxRecordedJobs)
            throw std::runtime_error("Too many recorded worksheet background jobs.");
        auto jobs=Json::array();
        auto records=doc.backgroundJobs;
        trimTypedJobHistory(records);
        for(const auto& job:records) {
            if(!validRecordedJob(job,doc.id))throw std::runtime_error("Invalid recorded worksheet background job.");
            jobs.push_back(encodeRecordedJob(job));
        }
        root["background_jobs"]={{"version",1},{"entries",std::move(jobs)}};
    }
    if (!doc.controls.empty()) {
        auto saved=Json::array();
        for (const auto& panel : doc.controls)
            if (std::ranges::any_of(doc.cells,[&](const auto& cell){return cell.id==panel.cell;}))
                saved.push_back(writeControlPanel(panel));
        if (saved.size()>maxPersistedPanels || saved.dump().size()>maxControlMetadata)
            throw std::runtime_error("Worksheet controls exceed their saved metadata allowance.");
        root["interactive_controls"]={{"version",1},{"panels",std::move(saved)}};
    }
    auto text=root.dump(2)+'\n';
    if(text.size()>maxFileBytes && root.contains("background_jobs")) {
        auto& jobs=root.at("background_jobs").at("entries");
        bool removed=false;
        for(auto& job:jobs) if(job.erase("typed_result")!=0)removed=true;
        if(removed)text=root.dump(2)+'\n';
    }
    if (text.size() > maxFileBytes) throw std::runtime_error("Worksheet exceeds the 4 MiB output limit.");
    return text;
}

std::string exportSource(const Worksheet& doc) {
    validate(doc);
    bool initialDirective = false;
    bool precedingCode = false;
    for (const auto& cell : doc.cells) {
        if (cell.kind != CellKind::Code) continue;
        for (const auto& token : language::lex(cell.source).tokens) {
            if (token.kind == language::TokenKind::Comment || token.kind == language::TokenKind::EndOfFile) continue;
            const auto tokenText = std::string_view(cell.source).substr(token.span.offset, token.span.length);
            if (tokenText == ";") continue;
            if (tokenText == "use_algebra") {
                if (precedingCode) throw std::runtime_error("Move use_algebra to the first code cell before exporting.");
                initialDirective = true;
            }
            precedingCode = true;
        }
    }
    std::string source = "% Exported Pentarnion Studio worksheet.\n";
    if (!initialDirective && doc.gamma != 1) {
        char digits[64];
        const auto conversion = std::to_chars(digits, digits + sizeof(digits), doc.gamma,
            std::chars_format::general, std::numeric_limits<double>::max_digits10);
        if (conversion.ec != std::errc{}) throw std::runtime_error("Could not export worksheet gamma.");
        source += "use_algebra(\"A_gamma\", gamma=" + std::string(digits, conversion.ptr) + ");\n";
    }
    for (const auto& cell : doc.cells) {
        if (cell.kind != CellKind::Code) continue;
        source += "\n% Worksheet cell " + cell.id + '\n';
        source += cell.source;
        source += '\n';
        if (source.size() > maxFileBytes) throw std::runtime_error("Export exceeds the Studio source limit.");
    }
    return source;
}

std::string cellIdentity(std::string_view physicalPath, std::string_view cellId) {
    if (!safeId(cellId)) throw std::runtime_error("Invalid worksheet cell identity.");
    return std::string(physicalPath) + "#cell=" + std::string(cellId);
}
}
