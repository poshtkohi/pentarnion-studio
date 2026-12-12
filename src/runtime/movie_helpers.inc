    std::optional<plotting::NativeFigureScene> movieScene_;
    std::size_t movieActionsSeen_=0;
    std::size_t actionsThroughLastMovieCapture_=0;
    std::shared_ptr<const void> movieFallbackOwner_=std::make_shared<const int>(0);

    const std::shared_ptr<const void>& movieOwner() const {
        return options_.movieOwner?options_.movieOwner:movieFallbackOwner_;
    }
    static bool moviePresentationAction(const FigureAction& action) {
        return action.kind==FigureActionKind::ShowMovie||action.kind==FigureActionKind::HideMovie;
    }
    plotting::NativeFigureScene& syncMovieScene() {
        if(!movieScene_) {
            if(options_.movieScene)movieScene_.emplace(*options_.movieScene);
            else movieScene_.emplace();
            if(options_.movieView)movieScene_->applyMovieView(*options_.movieView);
        }
        const auto& actions=result_.figureActions;
        if(movieActionsSeen_>actions.size())movieActionsSeen_=0;
        while(movieActionsSeen_<actions.size()) {
            const auto& action=actions[movieActionsSeen_];
            if(!moviePresentationAction(action))movieScene_->ingest(action);
            ++movieActionsSeen_;
        }
        return *movieScene_;
    }
    plotting::TrajectoryTracks trajectoryTracks(const Value& value, SourceSpan span,
            std::size_t expectedRows=0, std::size_t expectedBodies=0) {
        const auto samples=numericArray(value,span);
        const auto bodies=samples.columns/3;
        if(samples.components!=1||samples.logical||samples.rows<2||bodies==0||bodies>64||samples.columns%3)
            fail("R1022","Trajectory tracks require a finite real matrix with at least two rows and three coordinate columns per body.",span);
        if(expectedRows&&samples.rows!=expectedRows)
            fail("R1022","Trajectory tracks require one row for every saved time.",span);
        if(expectedBodies&&bodies!=expectedBodies)
            fail("R1022","Reference tracks require the same number of bodies as the main tracks.",span);
        plotting::TrajectoryTracks tracks(bodies);
        for(auto& track:tracks)track.reserve(samples.rows);
        for(std::size_t row=0;row<samples.rows;++row){
            chargeNumericWork(samples.columns,span);
            for(std::size_t body=0;body<bodies;++body){
                const auto k=row*samples.columns+body*3;
                tracks[body].push_back({samples.values[k],samples.values[k+1],samples.values[k+2]});
            }
        }
        return tracks;
    }

    std::shared_ptr<plotting::MovieClip> trajectoryMovie(int figure, const ChaosFields& fields,
            double fps, std::size_t bytes, SourceSpan span) {
        if(!fields.contains("times")||!fields.contains("tracks")||!fields.contains("duration_seconds"))
            fail("R1022","Trajectory movie creation requires times, tracks and duration_seconds.",span);
        if(fields.contains("max_frames"))
            fail("R1022","max_frames is only for captured figure recordings.",span);
        const double seconds=chaosNumber(&fields,"duration_seconds",0,span);
        const double trail=chaosNumber(&fields,"trail_time",8.5,span);
        const long double requestedFrames=static_cast<long double>(seconds)*fps;
        if(fps<1||fps>60||seconds<=0||!std::isfinite(requestedFrames)||
            requestedFrames>=static_cast<long double>(plotting::maximumStreamedMovieFrames)+.5L)
            fail("R1022","Use 1 to 60 fps and a positive playback duration yielding at most 1000000 frames.",span);
        if(trail<0)fail("R1022","trail_time must be nonnegative.",span);
        const auto count=std::max<std::size_t>(2,static_cast<std::size_t>(std::llround(requestedFrames)));
        auto timestamps=numericArray(fields.at("times"),span);
        auto& times=timestamps.values;
        if(timestamps.components!=1||timestamps.logical||(timestamps.rows!=1&&timestamps.columns!=1)||
            times.size()<2||std::adjacent_find(times.begin(),times.end(),std::greater_equal<double>{})!=times.end())
            fail("R1022","times requires at least two finite, strictly increasing real samples in a row or column vector.",span);
        auto tracks=trajectoryTracks(fields.at("tracks"),span,times.size());
        plotting::TrajectoryTracks references;
        if(const auto* reference=chaosOption(&fields,"reference_tracks"))
            references=trajectoryTracks(*reference,span,0,tracks.size());

        auto& scene=syncMovieScene();
        auto panels=scene.panels(figure);
        if(panels.size()!=1||panels.front().dimensions!=3)
            fail("R1022","Use one 3D panel as the camera and axes for a trajectory movie.",span);
        const auto data=std::make_shared<const plotting::TrajectoryMovie>(std::move(times),std::move(tracks),
            std::move(panels.front()),trail,std::move(references));
        return std::make_shared<plotting::MovieClip>(figure,scene.generation(figure),movieOwner(),fps,count,
            data->retainedBytes(),bytes,[data,count](std::size_t frame) {
                const auto fraction=static_cast<double>(frame-1)/static_cast<double>(count-1);
                return std::make_shared<const plotting::MovieFrame>(
                    data->frame(std::lerp(data->firstTime(),data->lastTime(),fraction)));
            },seconds);
    }

    void commitMovieScene() {
        if(!options_.movieScene||result_.figureActions.empty())return;
        if(!movieScene_&&!penta::interactiveToolboxAvailable(options_.numericModuleDirectory))return;
        // Legacy figure actions still use the desktop's established diagnostics.
        // An unsupported scene is reported if the author tries to record it.
        try{*options_.movieScene=std::move(syncMovieScene());}
        catch(const plotting::ExportError&){}
    }
    std::shared_ptr<plotting::MovieClip> movieHandle(const Value& value,SourceSpan span) {
        const auto* record=std::get_if<RecordValue>(&value);
        if(record&&(*record)->movie&&(*record)->movie->ownedBy(movieOwner()))return (*record)->movie;
        fail("R1022","Expected a live recording handle from moviecreate in this workspace.",span);
    }
    std::optional<Value> movieCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto& name=expression.text;
        if(name!="moviecreate"&&name!="moviecapture"&&name!="movieinfo"&&name!="movieplay"
            &&name!="moviepause"&&name!="movieseek"&&name!="movieexport"&&name!="movieclose"
            &&name!="figcamera")return {};
        const auto span=expression.span;
        try {
            penta::requireInteractiveToolbox(options_.numericModuleDirectory);
            if(!options_.allowFigures)fail("R1010","Figure recording requires Studio or --headless-figures.",span);
            if(name=="figcamera") {
                auto action=figureAction(FigureActionKind::SetCamera,span);
                const auto figure=integer(arguments.at(0),span), panel=integer(arguments.at(1),span);
                const auto* fields=chaosFields(arguments,2,{"azimuth","elevation"},span);
                if(figure<1||figure>64||panel<1||panel>64||!fields||!fields->contains("azimuth")||!fields->contains("elevation"))
                    fail("R1022","Use figcamera(figure, subplot, options(azimuth=degrees,elevation=degrees)).",span);
                action.figure=static_cast<int>(figure);
                action.subplotIndex=static_cast<int>(panel);
                action.cameraAzimuth=chaosNumber(fields,"azimuth",0,span);
                action.cameraElevation=chaosNumber(fields,"elevation",0,span);
                if(std::abs(action.cameraAzimuth)>36000||std::abs(action.cameraElevation)>90)
                    fail("R1022","Camera azimuth requires ±36000 degrees and elevation requires ±90 degrees.",span);
                action.cameraAzimuth=std::remainder(action.cameraAzimuth,360.0);
                syncMovieScene().ingest(action);
                result_.figureActions.push_back(std::move(action));
                ++movieActionsSeen_;
                return I(0);
            }
            if(name=="moviecreate") {
                const auto* fields=chaosFields(arguments,1,{"fps","max_frames","max_bytes","times","tracks",
                    "duration_seconds","trail_time","reference_tracks"},span);
                const auto id=integer(arguments.at(0),span);
                if(id<1||id>64)fail("R1022","Figure numbers must be in 1..64.",span);
                const auto figure=static_cast<int>(id);
                const auto fps=chaosNumber(fields,"fps",24,span);
                const auto bytes=static_cast<std::size_t>(chaosInteger(fields,"max_bytes",128*1024*1024,1024,256*1024*1024,span));
                auto result=std::make_shared<RecordData>();
                result->fields.emplace("figure",I(figure));
                const bool trajectory=fields&&(fields->contains("times")||fields->contains("tracks")||
                    fields->contains("duration_seconds")||fields->contains("trail_time")||fields->contains("reference_tracks"));
                if(trajectory)result->movie=trajectoryMovie(figure,*fields,fps,bytes,span);
                else{
                    const auto generation=syncMovieScene().generation(figure);
                    const auto frames=static_cast<std::size_t>(chaosInteger(fields,"max_frames",240,1,240,span));
                    result->movie=std::make_shared<plotting::MovieClip>(figure,generation,movieOwner(),fps,frames,bytes);
                }
                return RecordValue(std::move(result));
            }
            const auto movie=movieHandle(arguments.at(0),span);
            if(name=="moviecapture") {
                const auto frame = movie->capture(syncMovieScene());
                actionsThroughLastMovieCapture_ = result_.figureActions.size();
                return I(frame);
            }
            if(name=="movieinfo") {
                const auto status=movie->status();
                return makeRecord({{"frames",I(status.frames)},{"position",I(status.position)},
                    {"retained_bytes",I(status.retainedBytes)},{"fps",status.fps},
                    {"duration_seconds",status.durationSeconds},
                    {"display_time",status.position&&status.frames?status.durationSeconds*
                        (static_cast<double>(status.position-1)/static_cast<double>(status.frames)):0.0},
                    {"state",std::string(status.closed?"closed":status.playing?"playing":"paused")}},span);
            }
            if(name=="movieexport") {
                const auto* fields=chaosFields(arguments,2,{"format","width","height","fps","overwrite","max_bytes","max_seconds","create_directory"},span);
                const auto* destination=std::get_if<std::string>(&arguments.at(1));
                if(!destination)fail("R1022","Movie export requires a destination string.",span);
                plotting::VideoExportOptions settings;
                settings.fps=chaosNumber(fields,"fps",movie->status().fps,span);
                settings.image.width=static_cast<int>(chaosInteger(fields,"width",640,160,16000,span));
                settings.image.height=static_cast<int>(chaosInteger(fields,"height",360,120,16000,span));
                settings.image.overwrite=chaosInteger(fields,"overwrite",0,0,1,span)!=0;
                settings.image.cancellation=options_.cancellation;
                settings.maximumBytes=static_cast<std::uint64_t>(chaosInteger(fields,"max_bytes",256*1024*1024,1024,1024ll*1024*1024-1,span));
                settings.maximumSeconds=chaosNumber(fields,"max_seconds",60,span);
                const auto format=chaosText(fields,"format","avi",span);
                const auto source=movie->frameSource();
                settings.maximumFrames=source.size();
                const auto path = dataPath(*destination, span);
                if (chaosInteger(fields, "create_directory", 0, 0, 1, span))
                    createDataOutputDirectory(path, span);
                const auto report=plotting::exportMovie(source,path,format,settings,options_.numericModuleDirectory);
                return makeRecord({{"frames",I(report.frames)},{"bytes",I(report.bytes)},
                    {"width",I(settings.image.width)},{"height",I(settings.image.height)},
                    {"fps",report.fps},{"duration_seconds",penta::interactiveFrameDuration(report.frames,report.fps,options_.numericModuleDirectory)},
                    {"path",nativePathText(report.path)},{"manifest",nativePathText(report.manifest)},
                    {"codec",report.codec},{"format",format},{"status",std::string("exported")}},span);
            }
            if(name=="movieplay") {
                if(!options_.uiGuiHost)
                    fail("R1022","Movie preview is unavailable headlessly. Use movieexport to save the recording.",span);
                auto action=figureAction(FigureActionKind::ShowMovie,span);
                movie->play();
                action.movie=movie;
                result_.figureActions.push_back(std::move(action));
            } else if(name=="moviepause")movie->pause();
            else if(name=="movieseek"){
                const auto index=integer(arguments.at(1),span);
                if(index<1)fail("R1022","Movie frame numbers are one-based.",span);
                movie->seek(static_cast<std::size_t>(index));
            } else {
                auto action=figureAction(FigureActionKind::HideMovie,span);
                movie->close();
                action.movie=movie;
                result_.figureActions.push_back(std::move(action));
            }
            return I(0);
        } catch(const plotting::ExportError& error){
            fail(options_.cancellation&&options_.cancellation->load()?"R1006":"R1022",error.what(),span);
        } catch(const std::exception& error) {
            if(dynamic_cast<const Failure*>(&error))throw;
            fail("R1022",error.what(),span);
        }
    }
