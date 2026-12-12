    struct StreamCheckpoint {
        using Json=nlohmann::json;
        std::filesystem::path directory;
        std::unique_ptr<dataio::FileLease> lease;
        std::vector<bool> committed;
        Json buffer=Json::array();
        std::string manifestHash;
        std::size_t nextSegment=1;
        std::size_t restored=0;
        std::size_t cadence=32;
        static constexpr std::size_t maximumBufferedBytes=8*1024*1024;
        std::size_t bufferedBytes=0;

        std::filesystem::path segment() const {
            return directory/(std::to_string(nextSegment)+".json");
        }
    };

    std::shared_ptr<StreamCheckpoint> beginStreamCheckpoint(const Value& inputValue,const ParallelInput& input,
            const Value& callable,const std::string& name,const TaskConfiguration& config,SourceSpan span) {
        using Json=nlohmann::json;
        if(taskNesting_)fail("R2720","A stream checkpoint requires a foreground script or worksheet cell.",span);
        try {
            auto state=std::make_shared<StreamCheckpoint>();
            auto path=dataPath(name,span);
            if(path.extension()!=".json")fail("R2720","Use an explicit .json path for a stream checkpoint.",span);
            path=std::filesystem::weakly_canonical(path);
            auto lockPath=path;
            lockPath+=".lock";
            state->lease=std::make_unique<dataio::FileLease>(lockPath);
            state->directory=path;
            state->directory+=".rows";
            if(std::filesystem::is_symlink(state->directory))
                fail("R2720","The checkpoint segment directory cannot be a symbolic link.",span);
            state->cadence=config.checkpointEvery;
            const auto codec=dataOptions();
            Json inputs;
            if(input.range) {
                inputs={{"kind","integer-range"},{"first",std::to_string(input.range->start)},
                        {"step",std::to_string(input.range->step)},{"last",std::to_string(input.range->stop)}};
            } else if(const auto* real=std::get_if<RealRange>(&inputValue)) {
                inputs={{"kind","real-range"},{"first",real->start},{"step",real->step},{"last",real->stop}};
            } else inputs=encodeWorkspaceValue(inputValue,span);
            const Json manifest={{"format","PentarnionStreamCheckpoint"},{"version",1},
                {"callback",taskFunctionFingerprint(std::get<FunctionValue>(callable),span)},
                {"algebra",result_.analysis.program.algebraId},{"gamma",context_.gamma()},
                {"gamma_literal",result_.analysis.program.gammaSource},{"language",result_.analysis.program.languageVersion},
                {"seed",std::to_string(config.seed)},{"rng","splitmix64-mt19937_64-v1"},
                {"axis",config.rows?"rows":"vector"},{"rows",input.count},{"input",std::move(inputs)},
                {"data_directory",dataPath(".",span).generic_string()}};
            state->manifestHash=ode::detail::sha256(manifest.dump());
            const auto readChecked=[&](const std::filesystem::path& file) {
                bool tooDeep=false;
                auto json=Json::parse(dataio::readBytes(file,codec),[&](int depth,Json::parse_event_t,Json&){
                    tooDeep|=depth>48;return !tooDeep;
                });
                if(tooDeep)fail("R2720","Stream checkpoint nesting exceeds its allowance.",span);
                return json;
            };
            if(std::filesystem::exists(path)) {
                const auto previous=readChecked(path);
                if(!previous.at("manifest").is_object()||
                    previous.at("hash")!=ode::detail::sha256(previous.at("manifest").dump()))
                    fail("R2720","Stream checkpoint manifest integrity check failed.",span);
                if(previous.at("manifest")!=manifest)
                    fail("R2720","Stream checkpoint dependency changed: "+
                        checkpointDifference(previous.at("manifest"),manifest)+". Choose a new path for an intentional rerun.",span);
                if(!std::filesystem::is_directory(state->directory))
                    fail("R2720","Stream checkpoint segment directory is missing.",span);
            } else {
                if(!std::filesystem::create_directory(state->directory)&&!std::filesystem::is_empty(state->directory))
                    fail("R2720","Checkpoint segment directory is already occupied.",span);
                dataio::writeBytesAtomic(path,Json{{"manifest",manifest},{"hash",state->manifestHash}}.dump(),codec);
            }
            state->committed.resize(input.count);
            for(;std::filesystem::exists(state->segment());++state->nextSegment) {
                tick(span);
                if(std::filesystem::is_symlink(state->segment()))
                    fail("R2720","A checkpoint segment cannot be a symbolic link.",span);
                const auto file=readChecked(state->segment());
                const auto& rows=file.at("rows");
                if(file.at("manifest")!=state->manifestHash||file.at("sequence")!=state->nextSegment||
                    !rows.is_array()||rows.empty()||rows.size()>1024||
                    file.at("hash")!=ode::detail::sha256(rows.dump()))
                    fail("R2720","Stream checkpoint segment integrity check failed.",span);
                for(const auto& item:rows) {
                    const auto index=savedSize(item.at("row"),span);
                    if(!index||index>state->committed.size()||state->committed[index-1]||!item.at("value").is_object())
                        fail("R2720","Stream checkpoint contains an invalid or repeated row.",span);
                    state->committed[index-1]=true;
                    ++state->restored;
                }
            }
            for(const auto& file:std::filesystem::directory_iterator(state->directory)) {
                if(file.path().extension()!=".json")continue;
                const auto stem=file.path().stem().string();
                std::size_t ordinal=0;
                const auto parsed=std::from_chars(stem.data(),stem.data()+stem.size(),ordinal);
                if(parsed.ec!=std::errc()||parsed.ptr!=stem.data()+stem.size()||
                   !ordinal||ordinal>=state->nextSegment||std::to_string(ordinal)!=stem)
                    fail("R2720","Stream checkpoint segment sequence is invalid.",span);
            }
            return state;
        } catch(const dataio::Error& error) {
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R2720",error.what(),span);
        } catch(const nlohmann::json::exception& error) {
            fail("R2720","Invalid stream checkpoint data: "+std::string(error.what()),span);
        } catch(const std::filesystem::filesystem_error& error) {
            fail("R2720","Cannot access the stream checkpoint: "+std::string(error.what()),span);
        }
    }

    void commitStreamCheckpoint(StreamCheckpoint& state,SourceSpan span) {
        using Json=nlohmann::json;
        if(state.buffer.empty())return;
        try {
            const auto data=Json{{"manifest",state.manifestHash},{"sequence",state.nextSegment},
                {"hash",ode::detail::sha256(state.buffer.dump())},{"rows",state.buffer}}.dump();
            auto codec=dataOptions();
            // A single writer owns the lease and advances only after atomic replacement.
            if(std::filesystem::exists(state.segment()))fail("R2720","A stream checkpoint segment already exists.",span);
            dataio::writeBytesAtomic(state.segment(),data,codec);
            ++state.nextSegment;
            state.buffer.clear();
            state.bufferedBytes=0;
        } catch(const dataio::Error& error) {
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R2720",error.what(),span);
        }
    }