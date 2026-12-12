namespace {
QString moviePlayerStyle(const QPalette& palette){
    const bool dark=palette.color(QPalette::Window).lightness()<128;
    const QString background=dark?QStringLiteral("#151e29"):QStringLiteral("#f4f7fa");
    const QString text=dark?QStringLiteral("#edf3f8"):QStringLiteral("#172d3d");
    const QString matte=dark?QStringLiteral("#202c39"):QStringLiteral("#e8eef4");
    const QString outline=dark?QStringLiteral("#3d5366"):QStringLiteral("#cfdae4");
    const QString surface=dark?QStringLiteral("#202b37"):QStringLiteral("#ffffff");
    const QString accent=dark?QStringLiteral("#397aa4"):QStringLiteral("#1c6085");
    const QString hover=dark?QStringLiteral("#4389b0"):QStringLiteral("#174e6d");
    const QString muted=dark?QStringLiteral("#afc1cf"):QStringLiteral("#4c6577");
    return QStringLiteral(R"css(
QDialog#recordedFigurePlayer, QDialog#recordedFigureExport { background: %1; color: %2; }
#recordedFigureViewport {
    background: %3; border: 1px solid %4; border-radius: 10px;
}
#recordedFigureTransport, #recordedFigureExportOptions {
    background: %5; border: 1px solid %4; border-radius: 10px;
}
QLabel#recordedFigureTime, QLabel#recordedFigureCount, QLabel#recordedFigureStatus {
    color: %8; background: transparent;
}
QLabel#recordedFigureTime { font-weight: 600; }
QFrame#recordedFigureTransport QPushButton, QDialog#recordedFigureExport QPushButton {
    background: %5; color: %2; border: 1px solid %4; border-radius: 6px;
    min-height: 18px; padding: 5px 13px;
}
QFrame#recordedFigureTransport QPushButton:hover, QDialog#recordedFigureExport QPushButton:hover,
QFrame#recordedFigureTransport QPushButton:pressed, QDialog#recordedFigureExport QPushButton:pressed {
    background: %3; border-color: %6;
}
QFrame#recordedFigureTransport QPushButton#recordedFigurePlayback,
QDialog#recordedFigureExport QPushButton#recordedFigureSave {
    background: %6; color: white; border: 1px solid %6; font-weight: 600;
}
QFrame#recordedFigureTransport QPushButton#recordedFigurePlayback:hover,
QDialog#recordedFigureExport QPushButton#recordedFigureSave:hover,
QFrame#recordedFigureTransport QPushButton#recordedFigurePlayback:pressed,
QDialog#recordedFigureExport QPushButton#recordedFigureSave:pressed {
    background: %7; border-color: %7;
}
QFrame#recordedFigureTransport QPushButton:focus, QDialog#recordedFigureExport QPushButton:focus {
    border: 1px solid %7;
}
QFrame#recordedFigureTransport QPushButton#recordedFigurePlayback:focus,
QDialog#recordedFigureExport QPushButton#recordedFigureSave:focus {
    border: 2px solid #a6cce1; padding: 4px 12px;
}
QFrame#recordedFigureTransport QPushButton:disabled,
QFrame#recordedFigureTransport QPushButton#recordedFigurePlayback:disabled,
QDialog#recordedFigureExport QPushButton#recordedFigureSave:disabled {
    color: %8; background: %3; border-color: %4;
}
QSlider#recordedFigureFrame::groove:horizontal {
    height: 5px; border-radius: 2px; background: %3; border: 1px solid %4;
}
QSlider#recordedFigureFrame::sub-page:horizontal { background: %6; border-radius: 2px; }
QSlider#recordedFigureFrame::handle:horizontal {
    width: 12px; margin: -5px 0; border: 1px solid %6; border-radius: 7px; background: %5;
}
QSlider#recordedFigureFrame::handle:horizontal:hover, QSlider#recordedFigureFrame::handle:horizontal:focus {
    background: %6;
}
QDialog#recordedFigureExport QComboBox, QDialog#recordedFigureExport QSpinBox,
QDialog#recordedFigureExport QDoubleSpinBox {
    min-height: 23px; padding: 3px 8px; color: %2; background: %5;
    border: 1px solid %4; border-radius: 5px;
}
QDialog#recordedFigureExport QComboBox:focus, QDialog#recordedFigureExport QSpinBox:focus,
QDialog#recordedFigureExport QDoubleSpinBox:focus { border-color: %6; }
)css").arg(background,text,matte,outline,surface,accent,hover,muted);
}

class RecordedFrameView final : public QLabel {
public:
    explicit RecordedFrameView(QWidget* parent):QLabel(parent){
        setAccessibleName(tr("Recorded figure frame"));
        setObjectName(QStringLiteral("recordedFigureCanvas"));
        setMinimumSize(320,180);
        setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
        setAlignment(Qt::AlignCenter);
        setText(tr("Rendering frame…"));
    }
    void setFrame(QImage frame){
        frame_=std::move(frame);
        fitFrame();
    }
protected:
    void resizeEvent(QResizeEvent* event) override{
        QLabel::resizeEvent(event);
        fitFrame();
    }
private:
    void fitFrame(){
        if(frame_.isNull()||size().isEmpty())return;
        const qreal ratio=devicePixelRatioF();
        const QSize pixels=size()*ratio;
        auto scaled=frame_.scaled(pixels,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        scaled.setDevicePixelRatio(ratio);
        setPixmap(QPixmap::fromImage(std::move(scaled)));
    }
    QImage frame_;
};

class MoviePreview final : public QDialog {
public:
    MoviePreview(QWidget* parent,std::shared_ptr<plotting::MovieClip> clip)
        : QDialog(parent),clip_(std::move(clip)) {
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowFlag(Qt::WindowContextHelpButtonHint,false);
        setWindowTitle(tr("Recorded figure"));
        setObjectName(QStringLiteral("recordedFigurePlayer"));
        auto* layout=new QVBoxLayout(this);
        layout->setContentsMargins(14,14,14,14);
        layout->setSpacing(9);
        auto* viewport=new QFrame(this);
        viewport->setObjectName(QStringLiteral("recordedFigureViewport"));
        auto* viewportLayout=new QVBoxLayout(viewport);
        viewportLayout->setContentsMargins(9,9,9,9);
        image_=new RecordedFrameView(viewport);
        viewportLayout->addWidget(image_,1);
        layout->addWidget(viewport,1);

        auto* transport=new QFrame(this);
        transport->setObjectName(QStringLiteral("recordedFigureTransport"));
        auto* transportLayout=new QVBoxLayout(transport);
        transportLayout->setContentsMargins(12,7,12,10);
        transportLayout->setSpacing(5);
        auto* timeline=new QHBoxLayout;
        scrub_=new QSlider(Qt::Horizontal,transport);
        scrub_->setObjectName(QStringLiteral("recordedFigureFrame"));
        scrub_->setAccessibleName(tr("Movie frame"));
        scrub_->setMinimumHeight(20);
        timeline->addWidget(scrub_,1);
        time_=new QLabel(transport);
        time_->setObjectName(QStringLiteral("recordedFigureTime"));
        time_->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        time_->setToolTip(tr("Elapsed time / total duration"));
        time_->setMinimumWidth(time_->fontMetrics().horizontalAdvance(QStringLiteral("000.0 / 000.0 s")));
        timeline->addWidget(time_);
        transportLayout->addLayout(timeline);

        auto* tools=new QHBoxLayout;
        playback_=new QPushButton(tr("Play"),transport);
        playback_->setObjectName(QStringLiteral("recordedFigurePlayback"));
        playback_->setAutoDefault(false);
        playback_->setMinimumWidth(84);
        save_=new QPushButton(tr("Export…"),transport);
        save_->setObjectName(QStringLiteral("recordedFigureExportAction"));
        save_->setAutoDefault(false);
        stop_=new QPushButton(tr("Cancel export"),transport);
        stop_->setAutoDefault(false);
        stop_->hide();
        count_=new QLabel(transport);
        count_->setObjectName(QStringLiteral("recordedFigureCount"));
        tools->addWidget(playback_);
        tools->addWidget(count_);
        tools->addStretch();
        tools->addWidget(stop_);
        tools->addWidget(save_);
        transportLayout->addLayout(tools);
        message_=new QLabel(transport);
        message_->setObjectName(QStringLiteral("recordedFigureStatus"));
        message_->setWordWrap(true);
        message_->hide();
        transportLayout->addWidget(message_);
        layout->addWidget(transport);
        setStyleSheet(moviePlayerStyle(palette()));
        setTabOrder(playback_,scrub_);
        setTabOrder(scrub_,save_);
        timer_=new QTimer(this);
        timer_->setTimerType(Qt::PreciseTimer);
        connect(timer_,&QTimer::timeout,this,[this] {
            const auto status=clip_->status();
            if(status.closed){close();return;}
            if(!rasterPending_ && drawnFrame_==status.position && status.playing) {
                if(status.generated && playClock_.isValid()) {
                    // Display the most recent frame due on the wall clock. A slow
                    // render may skip frames while still reaching the final sample.
                    const auto seconds=static_cast<double>(playClock_.elapsed())/1000.0;
                    const auto ticks=std::min(static_cast<double>(status.frames),
                        seconds/status.durationSeconds*static_cast<double>(status.frames));
                    const auto target=std::min(status.frames+1,anchorFrame_+static_cast<std::size_t>(ticks));
                    scheduledFrame_=std::min(target,status.frames);
                    clip_->advanceTo(target);
                } else clip_->advance();
            }
            refresh();
        });
        connect(playback_,&QPushButton::clicked,this,[this]{
            interact([this]{if(clip_->status().playing)clip_->pause();else clip_->play();});
        });
        connect(scrub_,&QSlider::valueChanged,this,[this](int frame){
            interact([this,frame]{clip_->seek(static_cast<std::size_t>(frame));});
        });
        connect(save_,&QPushButton::clicked,this,[this]{exportDialog();});
        connect(stop_,&QPushButton::clicked,this,[this]{
            if(!exportCancel_)return;
            exportCancel_->store(true);
            stop_->setEnabled(false);
            setMessage(tr("Cancelling export…"));
        });
        const auto canvas=currentCanvasSize();
        const auto space=screen()?screen()->availableGeometry().size():QSize(1280,800);
        const auto maximum=QSize(std::clamp(space.width()-88,340,980),std::clamp(space.height()-190,190,650));
        resize(canvas.scaled(maximum,Qt::KeepAspectRatio)+QSize(48,125));
        startPlaybackTimer();
        refresh();
    }
    ~MoviePreview() override {
        if(renderCancel_)renderCancel_->store(true);
        if(exportCancel_)exportCancel_->store(true);
        try{clip_->pause();}catch(const std::exception&){}
    }
    const plotting::MovieClip* clip() const noexcept{return clip_.get();}
    void replaceTrajectory(std::shared_ptr<plotting::MovieClip> clip) {
        if(renderCancel_) renderCancel_->store(true);
        try{clip_->pause();}catch(const std::exception&){}
        clip_=std::move(clip);
        drawnFrame_=0;
        playClock_.invalidate();
        startPlaybackTimer();
        refresh();
    }
    void refresh() {
        const auto state=clip_->status();
        if(state.closed){close();return;}
        if(state.generated) {
            if(!state.playing) playClock_.invalidate();
            else if(!playClock_.isValid() || state.position!=scheduledFrame_) {
                anchorFrame_=scheduledFrame_=state.position;
                playClock_.start();
            }
        }
        {
            const QSignalBlocker silent(scrub_);
            scrub_->setRange(1,static_cast<int>(state.frames));
            scrub_->setValue(static_cast<int>(state.position));
        }
        scrub_->setEnabled(state.frames>1);
        playback_->setText(state.playing?tr("Pause"):tr("Play"));
        playback_->setEnabled(state.frames>0);
        save_->setEnabled(state.frames>0&&!exportCancel_);
        count_->setText(tr("Frame %1 of %2").arg(state.position).arg(state.frames));
        const double elapsed=state.position?
            static_cast<double>(state.position-1)/static_cast<double>(state.frames)*state.durationSeconds:0.0;
        time_->setText(tr("%L1 / %L2 s").arg(elapsed,0,'f',2).arg(state.durationSeconds,0,'f',2));
        if(rasterPending_) {
            if(state.position!=requestedFrame_) renderCancel_->store(true);
            return;
        }
        if(!state.position||drawnFrame_==state.position)return;
        const auto clip=clip_;
        const auto cancellation=std::make_shared<std::atomic_bool>(false);
        renderCancel_=cancellation;
        rasterPending_=true;
        const QPointer<MoviePreview> guarded(this);
        const auto index=state.position;
        requestedFrame_=index;
        QThreadPool::globalInstance()->start([guarded,cancellation,clip,index]{
            QImage preview;
            QString error;
            if(!cancellation->load())try{
                const auto frame=clip->frame(index);
                if(!frame) throw plotting::ExportError("Movie frame is unavailable.");
                plotting::PngOptions options;
                const auto size=movieCanvasSize(*frame);
                options.width=size.width();
                options.height=size.height();
                options.cancellation=cancellation;
                const auto rgb=plotting::renderMovieFrame(*frame,options);
                preview=QImage(rgb.data(),options.width,options.height,options.width*3,QImage::Format_RGB888).copy();
            }catch(const std::exception& exception){error=QString::fromUtf8(exception.what());}
            QMetaObject::invokeMethod(qApp,[guarded,preview=std::move(preview),error,index,clip,cancellation]{
                if(!guarded)return;
                guarded->rasterPending_=false;
                const auto state=guarded->clip_->status();
                if(state.closed){guarded->close();return;}
                if(!cancellation->load() && clip==guarded->clip_ && state.position==index){
                    guarded->drawnFrame_=state.position;
                    if(preview.isNull()){
                        guarded->clip_->pause();
                        guarded->setMessage(error);
                    }else{
                        guarded->image_->setFrame(std::move(preview));
                    }
                }
                guarded->refresh();
            },Qt::QueuedConnection);
        });
    }
private:
    QSize currentCanvasSize() const {
        const auto status=clip_->status();
        // Generated movies use one panel. Its default size doesn't require
        // building an extra trajectory frame on the desktop thread.
        if(!status.generated)
            if(const auto frame=clip_->frame(status.position)) return movieCanvasSize(*frame);
        return {960,540};
    }
    void startPlaybackTimer() {
        const auto status=clip_->status();
        const int interval=status.generated&&status.frames>0?
            std::max(8,qRound(500.0*status.durationSeconds/static_cast<double>(status.frames))):
            std::max(16,qRound(1000.0/status.fps));
        timer_->start(interval);
    }
    static QSize movieCanvasSize(const plotting::MovieFrame& frame){
        return {std::max(960,frame.layout.columns*240),std::max(540,frame.layout.rows*180)};
    }
    void setMessage(const QString& text){
        message_->setText(text);
        message_->setVisible(!text.isEmpty());
    }
    void interact(const std::function<void()>& action) {
        try{action();refresh();}
        catch(const std::exception& error){setMessage(QString::fromUtf8(error.what()));}
    }
    void exportDialog(){
        if(exportCancel_)return;
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Export recorded figure"));
        dialog.setWindowFlag(Qt::WindowContextHelpButtonHint,false);
        dialog.setObjectName(QStringLiteral("recordedFigureExport"));
        auto* layout=new QVBoxLayout(&dialog);
        layout->setContentsMargins(18,18,18,16);
        layout->setSpacing(12);
        auto* form=new QFrame(&dialog);
        form->setObjectName(QStringLiteral("recordedFigureExportOptions"));
        auto* fields=new QFormLayout(form);
        fields->setContentsMargins(16,15,16,15);
        fields->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        fields->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        fields->setHorizontalSpacing(16);
        fields->setVerticalSpacing(11);
        auto* format=new QComboBox(form);
        format->setObjectName(QStringLiteral("recordedFigureFormat"));
        if(plotting::movieMp4Available())format->addItem(tr("MP4 (H.264)"),QStringLiteral("mp4"));
        format->addItem(tr("Uncompressed AVI"),QStringLiteral("avi"));
        format->addItem(tr("PNG sequence"),QStringLiteral("png"));
        const QSize size=currentCanvasSize();
        auto* dimensions=new QHBoxLayout;
        dimensions->setSpacing(8);
        auto* width=new QSpinBox(form);
        width->setAccessibleName(tr("Width in pixels"));
        width->setRange(160,16000);width->setValue(size.width());
        width->setSuffix(tr(" px"));
        auto* height=new QSpinBox(form);
        height->setAccessibleName(tr("Height in pixels"));
        height->setRange(120,16000);height->setValue(size.height());
        height->setSuffix(tr(" px"));
        dimensions->addWidget(width,1);
        dimensions->addWidget(new QLabel(QStringLiteral("×"),form));
        dimensions->addWidget(height,1);
        auto* fps=new QDoubleSpinBox(form);
        fps->setRange(1,60);
        fps->setValue(clip_->status().fps);
        fps->setSuffix(tr(" fps"));
        auto* overwrite=new QCheckBox(tr("Replace existing export"),form);
        fields->addRow(tr("&Format"),format);
        fields->addRow(tr("Resolution"),dimensions);
        fields->addRow(tr("Frame &rate"),fps);
        fields->addRow(QString(),overwrite);
        auto* validation=new QLabel(tr("MP4 requires an even width and height."),form);
        validation->setObjectName(QStringLiteral("recordedFigureStatus"));
        validation->setWordWrap(true);
        fields->addRow(validation);
        layout->addWidget(form);
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel,&dialog);
        auto* confirm=buttons->button(QDialogButtonBox::Save);
        confirm->setObjectName(QStringLiteral("recordedFigureSave"));
        confirm->setText(tr("Export"));
        confirm->setDefault(true);
        layout->addWidget(buttons);
        const auto validate=[format,width,height,confirm,validation]{
            const bool mp4=format->currentData().toString()==QLatin1String("mp4");
            width->setSingleStep(mp4?2:1);
            height->setSingleStep(mp4?2:1);
            const bool valid=!mp4||(width->value()%2==0&&height->value()%2==0);
            confirm->setEnabled(valid);
            validation->setVisible(!valid);
        };
        connect(format,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,validate);
        connect(width,qOverload<int>(&QSpinBox::valueChanged),&dialog,validate);
        connect(height,qOverload<int>(&QSpinBox::valueChanged),&dialog,validate);
        validate();
        dialog.setStyleSheet(moviePlayerStyle(palette()));
        dialog.setMinimumWidth(468);
        dialog.adjustSize();
        connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        if(dialog.exec()!=QDialog::Accepted)return;
        const auto selected=format->currentData().toString();
        const bool sequence=selected=="png";
        const auto document=sequence?QStringLiteral("recording-frames"):QStringLiteral("recording.")+selected;
        const auto filter=sequence?tr("All names (*)"):selected=="mp4"?tr("MP4 video (*.mp4)"):tr("AVI video (*.avi)");
        auto path=QFileDialog::getSaveFileName(this,
            sequence?tr("Name the PNG sequence folder"):tr("Save recorded video"),document,filter);
        if(path.isEmpty())return;
        if(!sequence&&QFileInfo(path).suffix().isEmpty())path+=QLatin1Char('.')+selected;
        interact([&]{
            const auto frames=clip_->frameSource();
            plotting::VideoExportOptions settings;
            settings.fps=fps->value();
            if(clip_->status().generated) {
                settings.maximumFrames=frames.size();
                settings.maximumSeconds=std::clamp(3.0*frames.size()/settings.fps,60.0,3600.0);
            }
            settings.image.width=width->value();
            settings.image.height=height->value();
            settings.image.overwrite=overwrite->isChecked();
            settings.image.cancellation=std::make_shared<std::atomic_bool>(false);
            exportCancel_=settings.image.cancellation;
            save_->setEnabled(false);
            stop_->setEnabled(true);
            stop_->show();
            setMessage(tr("Exporting %1 frames…").arg(frames.size()));
            const QPointer<MoviePreview> guarded(this);
            settings.progress=[guarded](std::size_t frame,std::size_t total){
                QMetaObject::invokeMethod(qApp,[guarded,frame,total]{
                    if(guarded&&guarded->exportCancel_&&!guarded->exportCancel_->load())
                        guarded->setMessage(tr("Exported %1 of %2 frames…").arg(frame).arg(total));
                },Qt::QueuedConnection);
            };
            const auto encoded=path.toUtf8();
            const auto destination=std::filesystem::path(std::u8string(encoded.constBegin(),encoded.constEnd()));
            QThreadPool::globalInstance()->start([guarded,frames,settings,destination,selected]{
                QString result;
                try{
                    const auto report=plotting::exportMovie(frames,destination,selected.toStdString(),settings);
                    result=tr("Saved %1 frames (%2 bytes).").arg(report.frames).arg(report.bytes);
                }catch(const std::exception& error){result=QString::fromUtf8(error.what());}
                QMetaObject::invokeMethod(qApp,[guarded,result]{
                    if(!guarded)return;
                    guarded->exportCancel_.reset();
                    guarded->stop_->hide();
                    guarded->setMessage(result);
                    guarded->refresh();
                },Qt::QueuedConnection);
            });
        });
    }
    std::shared_ptr<plotting::MovieClip> clip_;
    std::shared_ptr<std::atomic_bool> renderCancel_,exportCancel_;
    RecordedFrameView* image_=nullptr;
    QLabel *time_=nullptr,*count_=nullptr,*message_=nullptr;
    QSlider* scrub_=nullptr;
    QTimer* timer_=nullptr;
    QPushButton *playback_=nullptr,*save_=nullptr,*stop_=nullptr;
    QElapsedTimer playClock_;
    std::size_t anchorFrame_=1,scheduledFrame_=1;
    std::size_t drawnFrame_=0,requestedFrame_=0;
    bool rasterPending_=false;
};
}
