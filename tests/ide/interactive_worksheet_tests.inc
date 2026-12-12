void WorksheetTests::interactiveInputModes() {
    runtime::UiPanelSnapshot panel{};
    panel.id=21;
    panel.key="model";
    panel.figure=1;
    using Mode=runtime::UiUpdate;
    const auto sliderSpec=[](std::string key,Mode mode) {
        runtime::UiControlSpec control{};
        control.key=key;
        control.label=key;
        control.binding=key;
        control.kind=runtime::UiControlKind::Slider;
        control.update=mode;
        control.min=std::int64_t{0};
        control.max=std::int64_t{10};
        control.step=std::int64_t{1};
        control.value=std::int64_t{0};
        return control;
    };
    panel.controls={sliderSpec("phase",Mode::Release),sliderSpec("gain",Mode::Drag),
        sliderSpec("count",Mode::Run),sliderSpec("limit",Mode::Run)};
    std::vector<runtime::UiInput> events;
    QWidget textViewport;
    textViewport.setCursor(Qt::IBeamCursor);
    InteractivePanelWidget widget(panel,true,[&](const auto& input) {events.push_back(input);return true;},
                                  {},{},&textViewport);
    QCOMPARE(textViewport.cursor().shape(),Qt::IBeamCursor);
    QCOMPARE(widget.cursor().shape(),Qt::ArrowCursor);
    const auto* title=widget.findChild<QLabel*>(QStringLiteral("interactivePanelTitle"));
    QVERIFY(title);
    QCOMPARE(title->cursor().shape(),Qt::ArrowCursor);
    QHash<QString,QSlider*> sliders;
    for (auto* control:widget.findChildren<QSlider*>()) sliders.insert(control->property("controlKey").toString(),control);
    QCOMPARE(sliders.size(),4);
    auto* phase=sliders.value("phase");
    QCOMPARE(phase->cursor().shape(),Qt::ArrowCursor);
    phase->setSliderDown(true);
    phase->setValue(2);
    phase->setValue(4);
    QVERIFY(events.empty());
    phase->setSliderDown(false);
    QCOMPARE(events.size(),std::size_t(1));
    QCOMPARE(std::get<std::int64_t>(events.front().changes.at("phase")),std::int64_t(4));

    auto* gain=sliders.value("gain");
    gain->setSliderDown(true);
    gain->setValue(3);
    gain->setValue(8);
    gain->setValue(10);
    gain->setSliderDown(false);
    QCOMPARE(events.size(),std::size_t(2));
    QCOMPARE(std::get<std::int64_t>(events.back().changes.at("gain")),std::int64_t(10));

    sliders.value("count")->setValue(5);
    sliders.value("limit")->setValue(6);
    QCOMPARE(events.size(),std::size_t(2));
    auto* run=widget.findChild<QPushButton*>(QStringLiteral("implicitInteractiveRun"));
    QVERIFY(run);
    QCOMPARE(run->cursor().shape(),Qt::ArrowCursor);
    run->click();
    QCOMPARE(events.size(),std::size_t(3));
    QCOMPARE(events.back().kind,runtime::UiInputKind::Run);
    QCOMPARE(events.back().changes.size(),std::size_t(2));
    QCOMPARE(std::get<std::int64_t>(events.back().changes.at("count")),std::int64_t(5));
    QCOMPARE(std::get<std::int64_t>(events.back().changes.at("limit")),std::int64_t(6));

    panel.controls[0].value=std::int64_t{4};
    panel.controls[1].value=std::int64_t{10};
    panel.controls[2].value=std::int64_t{5};
    panel.controls[3].value=std::int64_t{6};
    widget.accept(panel);
    panel.controls[0].value=std::int64_t{7};
    widget.accept(panel);
    QCOMPARE(events.size(),std::size_t(3));
    QCOMPARE(phase->value(),7);
}

void WorksheetTests::interactiveSettingsStayInert() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path=dir.filePath(QStringLiteral("saved-controls.pw"));
    worksheet::Worksheet original;
    original.id="saved-controls";
    original.cells.push_back({"cell","error(\"A saved worksheet was executed.\");",worksheet::CellKind::Code,{}});
    runtime::UiPanelSnapshot panel{};
    panel.key="parameters";
    panel.cell="cell";
    panel.figure=1;
    panel.inlinePlacement=true;
    panel.persist=true;
    panel.appearance={runtime::UiPanelTheme::Graphite,"#9CC2EF","Worksheet parameters"};
    runtime::UiControlSpec sampleCount;
    sampleCount.key="samples";
    sampleCount.binding="samples";
    sampleCount.label="Number of samples";
    sampleCount.kind=runtime::UiControlKind::Slider;
    sampleCount.update=runtime::UiUpdate::Run;
    sampleCount.min=std::int64_t{0};
    sampleCount.max=std::int64_t{100};
    sampleCount.step=std::int64_t{5};
    sampleCount.value=std::int64_t{40};
    sampleCount.staged=std::int64_t{75};
    panel.controls.push_back(sampleCount);
    original.controls.push_back(panel);
    QVERIFY(writeSheet(path,original));

    WorksheetEditor sheet(false);
    QString error;
    QVERIFY2(sheet.open(path,&error),qPrintable(error));
    auto* slider=sheet.findChild<QSlider*>(QStringLiteral("interactiveSlider"));
    QVERIFY(slider);
    QVERIFY(!slider->isEnabled());
    QCOMPARE(slider->value(),15);
    const auto* card=sheet.findChild<QFrame*>(QStringLiteral("interactiveControlPanel"));
    QVERIFY(card);
    QCOMPARE(card->property("panelTheme").toString(),QStringLiteral("graphite"));
    QVERIFY(card->styleSheet().contains(QStringLiteral("#9cc2ef")));
    auto* title=card->findChild<QLabel*>(QStringLiteral("interactivePanelTitle"));
    QVERIFY(title);
    QCOMPARE(title->text(),QStringLiteral("Worksheet parameters"));
    auto* pending=card->findChild<QLabel*>(QStringLiteral("interactiveControlValue"));
    QVERIFY(pending && pending->property("pending").toBool());
    QVERIFY(pending->text().contains(QStringLiteral("75")));
    QVERIFY(!sheet.hasUnsavedState());
    sheet.clearOutputs();
    QVERIFY2(sheet.save(path,true,&error),qPrintable(error));
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto decoded=worksheet::decode(saved.readAll().toStdString());
    QCOMPARE(decoded.controls.size(),std::size_t(1));
    QCOMPARE(std::get<std::int64_t>(*decoded.controls.front().controls.front().value),40);
    QCOMPARE(std::get<std::int64_t>(*decoded.controls.front().controls.front().staged),75);
    QVERIFY(decoded.controls.front().appearance==panel.appearance);
    auto invalidAccent=worksheet::encode(decoded);
    const auto accentPosition=invalidAccent.find("#9CC2EF");
    QVERIFY(accentPosition!=std::string::npos);
    invalidAccent.replace(accentPosition,7,"invalid");
    const auto recovered=worksheet::decode(invalidAccent);
    QCOMPARE(recovered.controls.size(),std::size_t(1));
    QVERIFY(recovered.controls.front().appearance.accent.empty());
    QCOMPARE(std::get<std::int64_t>(*recovered.controls.front().controls.front().staged),75);
    QVERIFY(decoded.controls.front().document.empty());
    QCOMPARE(decoded.controls.front().id,std::uint64_t(0));
}

void WorksheetTests::interactiveControlsRunFromScriptAndWorksheet() {
    if (!interactiveToolboxAvailable()) QSKIP("The optional Interactive Controls and Animation Toolbox is absent.");
    const std::string source=R"(
function void draw(integer count, integer clicks) {
    figure(1);
    plot([0,1],[count,clicks]);
    display("controls snapshot",count,clicks);
}
integer count=4;
integer clicks=0;
figure(1);
record panel=uipanel("controls",1,options(placement="auto",persist=true,
    theme="paper",accent="#186782",title="Model controls"));
uislider(panel,"count",count,options(label="Count",min=0,max=10,step=1,update="run"));
uibutton(panel,"clicks",clicks,options(label="Run",role="run"));
uion(panel,@draw);
uishow(panel);
draw(count,clicks);
)";
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path=dir.filePath(QStringLiteral("controls.p"));
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const auto bytes=QByteArray::fromStdString(source);
        QCOMPARE(file.write(bytes),bytes.size());
    }
    const auto worksheetPath=dir.filePath(QStringLiteral("controls.pw"));
    worksheet::Worksheet document;
    document.id="controls-document";
    document.cells.push_back({"controls-cell",source,worksheet::CellKind::Code,{}});
    QVERIFY(writeSheet(worksheetPath,document));

    {
        MainWindow studio(false,nullptr,false);
        QString error;
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        QTRY_VERIFY(!studio.isWorking());
        QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
        QTRY_VERIFY(!studio.isWorking());
        QVERIFY(studio.figureManager()->containsFigure(1));
        auto* slider=studio.findChild<QSlider*>(QStringLiteral("interactiveSlider"));
        QVERIFY(slider && slider->isEnabled());
        const auto* card=slider->window()->findChild<QFrame*>(QStringLiteral("interactiveControlPanel"));
        QVERIFY(card);
        QCOMPARE(card->property("panelTheme").toString(),QStringLiteral("paper"));
        QVERIFY(card->styleSheet().contains(QStringLiteral("#186782")));
        QCOMPARE(slider->value(),4);
        slider->setValue(7);
        QCOMPARE(studio.figureManager()->figureState(1)->curves.front().points.front()[1],4.0);
        auto* run=studio.findChild<QPushButton*>(QStringLiteral("interactiveButton"));
        QVERIFY(run);
        run->click();
        run->click();
        QTRY_COMPARE(studio.figureManager()->figureState(1)->curves.front().points.back()[1],2.0);
        QCOMPARE(studio.figureManager()->figureState(1)->curves.front().points.front()[1],7.0);
    }
    {
        MainWindow studio(false,nullptr,false);
        QString error;
        QVERIFY2(studio.openSourcePath(worksheetPath,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        QVERIFY(!sheet->findChild<QSlider*>(QStringLiteral("interactiveSlider")));
        emit sheet->runRequested(true);
        QTRY_VERIFY(!studio.isWorking());
        auto* slider=sheet->findChild<QSlider*>(QStringLiteral("interactiveSlider"));
        QVERIFY(slider && slider->isEnabled());
        const auto* card=slider->window()->findChild<QFrame*>(QStringLiteral("interactiveControlPanel"));
        QVERIFY(card);
        QCOMPARE(card->property("panelTheme").toString(),QStringLiteral("paper"));
        QVERIFY(card->styleSheet().contains(QStringLiteral("#186782")));
        slider->setValue(9);
        QVERIFY2(sheet->save(worksheetPath,true,&error),qPrintable(error));
    }
    {
        MainWindow studio(false,nullptr,false);
        QString error;
        QVERIFY2(studio.openSourcePath(worksheetPath,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        auto* slider=sheet->findChild<QSlider*>(QStringLiteral("interactiveSlider"));
        QVERIFY(slider && slider->isEnabled());
        QCOMPARE(slider->value(),9);
    }
}

void WorksheetTests::savedInteractiveWorksheetReopensReady() {
    if (!interactiveToolboxAvailable()) QSKIP("The optional Interactive Controls and Animation Toolbox is absent.");
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("reopen-controls.pw"));
    const auto artifact=directory.filePath(QStringLiteral("explicit-run-only.png"));
    const auto alteredPath=directory.filePath(QStringLiteral("edited-controls.pw"));
    const std::string source=R"p(
function void draw(integer gain, integer samples) {
    figure(1);
    plotstyle(options(colors=[0.84,0.16,0.31;0.12,0.43,0.26],line_width=3.25,legend_visible=0));
    plot([0,1],[gain,samples]);
    title("Restored styled figure");
    display("callback validated",gain,samples);
}
integer gain=4;
integer samples=2;
figure(1);
record panel=uipanel("resume",1,options(placement="auto",persist=true,
    theme="graphite",accent="#9CC2EF",title="Saved parameters"));
uislider(panel,"gain",gain,options(label="Gain",min=0,max=10,step=1,update="release"));
uislider(panel,"samples",samples,options(label="Samples",min=0,max=10,step=1,update="run"));
uion(panel,@draw);
uishow(panel);
draw(gain,samples);
exportgraphics("explicit-run-only.png",options(width_cm=12,height_cm=8,dpi=100,overwrite=1));
)p";
    worksheet::Worksheet document;
    document.id="reopen-controls";
    document.cells.push_back({"scene",source,worksheet::CellKind::Code,{}});
    QVERIFY(writeSheet(path,document));

    const auto sliderFor=[](WorksheetEditor* sheet,const char* key) -> QSlider* {
        for (auto* slider:sheet->findChildren<QSlider*>(QStringLiteral("interactiveSlider")))
            if (slider->property("controlKey").toString()==QString::fromLatin1(key) && slider->isEnabled())
                return slider;
        return nullptr;
    };
    const auto figureFor=[](WorksheetEditor* sheet) -> std::optional<FigureState> {
        auto* viewer=sheet->findChild<FigureManager*>(QStringLiteral("figureManager"));
        return viewer ? viewer->figureState(1) : std::nullopt;
    };
    const auto ordinate=[&](WorksheetEditor* sheet,std::size_t index) {
        const auto figure=figureFor(sheet);
        if (!figure || figure->curves.empty() || figure->curves.front().points.size()<=index) return -1.0;
        return figure->curves.front().points[index][1];
    };
    const auto readSaved=[&] {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return worksheet::Worksheet{};
        return worksheet::decode(file.readAll().toStdString());
    };
    QImage savedPicture;

    {
        MainWindow studio(false,nullptr,false);
        studio.resize(1440,1000);
        studio.show();
        QString error;
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        QVERIFY2(studio.runCurrentDocument(&error),qPrintable(error));
        QTRY_VERIFY(!studio.isWorking());
        QCOMPARE(studio.problemCount(),0);
        QVERIFY(QFile::exists(artifact));

        auto* gain=sliderFor(sheet,"gain");
        auto* samples=sliderFor(sheet,"samples");
        QVERIFY(gain && samples);
        QCOMPARE(gain->value(),4);
        QTest::keyClick(gain,Qt::Key_Right);
        QTRY_COMPARE(ordinate(sheet,0),5.0);
        QCOMPARE(ordinate(sheet,1),2.0);
        samples=sliderFor(sheet,"samples");
        QVERIFY(samples);
        samples->setValue(8);
        QCOMPARE(ordinate(sheet,1),2.0);
        QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
        const auto persisted=readSaved();
        QCOMPARE(persisted.controls.size(),std::size_t(1));
        QCOMPARE(persisted.controls.front().controls.size(),std::size_t(2));
        const auto& inputs=persisted.controls.front().controls;
        QVERIFY(inputs[0].value && inputs[1].value && inputs[1].staged);
        QCOMPARE(std::get<std::int64_t>(*inputs[0].value),5);
        QCOMPARE(std::get<std::int64_t>(*inputs[1].value),2);
        QCOMPARE(std::get<std::int64_t>(*inputs[1].staged),8);
        QVERIFY(persisted.cells.front().recorded);
        const auto& png=persisted.cells.front().recorded->plotPng;
        savedPicture=QImage::fromData(QByteArray::fromBase64(QByteArray::fromStdString(png)),"PNG");
        QVERIFY(!savedPicture.isNull());
        QVERIFY(QFile::remove(artifact));
    }

    {
        MainWindow studio(false,nullptr,false);
        studio.resize(1440,1000);
        studio.show();
        QSignalSpy completed(&studio,&MainWindow::workFinished);
        QString error;
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        QCoreApplication::processEvents();
        QVERIFY(!studio.isWorking());
        QCOMPARE(completed.size(),0);
        QVERIFY(!QFile::exists(artifact));

        auto* gain=sliderFor(sheet,"gain");
        auto* samples=sliderFor(sheet,"samples");
        QVERIFY(gain && samples);
        QCOMPARE(gain->value(),5);
        QCOMPARE(samples->value(),8);
        auto* card=sheet->findChild<QFrame*>(QStringLiteral("interactiveControlPanel"));
        QVERIFY(card);
        QCOMPARE(card->property("panelTheme").toString(),QStringLiteral("graphite"));
        QVERIFY(card->styleSheet().contains(QStringLiteral("#9cc2ef")));
        auto* pending=samples->parentWidget()->findChild<QLabel*>(QStringLiteral("interactiveControlValue"));
        QVERIFY(pending && pending->property("pending").toBool());
        auto* preview=sheet->findChild<QLabel*>(QStringLiteral("worksheetPlotPreview"));
        QVERIFY(preview);
        QCOMPARE(preview->pixmap().toImage().convertToFormat(QImage::Format_RGB32),
                 savedPicture.convertToFormat(QImage::Format_RGB32));

        QTest::keyClick(gain,Qt::Key_Right);
        QTRY_COMPARE(ordinate(sheet,0),6.0);
        QCOMPARE(ordinate(sheet,1),2.0); // Moving Gain must not apply the staged Samples.
        const auto figure=figureFor(sheet);
        QVERIFY(figure);
        QCOMPARE(figure->title,QStringLiteral("Restored styled figure"));
        QCOMPARE(figure->style.lineWidth,3.25);
        QVERIFY(!figure->style.legendVisible);
        const std::array<double,3> expectedColor{0.84,0.16,0.31};
        QVERIFY(!figure->style.colors.empty());
        QCOMPARE(figure->style.colors.front(),expectedColor);
        QVERIFY(!QFile::exists(artifact)); // Setup must stop at uishow before the later export.

        auto* run=sheet->findChild<QPushButton*>(QStringLiteral("implicitInteractiveRun"));
        QVERIFY(run && run->isEnabled());
        run->click();
        QTRY_COMPARE(ordinate(sheet,1),8.0);
        QCOMPARE(ordinate(sheet,0),6.0);
        gain=sliderFor(sheet,"gain");
        QVERIFY(gain);
        QTest::keyClick(gain,Qt::Key_Right);
        QTRY_COMPARE(ordinate(sheet,0),7.0);
        QCOMPARE(ordinate(sheet,1),8.0);
        samples=sliderFor(sheet,"samples");
        QVERIFY(samples);
        samples->setValue(9);
        QVERIFY2(studio.saveCurrentDocument(&error),qPrintable(error));
        QCOMPARE(studio.problemCount(),0);
        QVERIFY(!QFile::exists(artifact));
    }

    {
        MainWindow studio(false,nullptr,false);
        QString error;
        QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
        auto* sheet=studio.currentWorksheet();
        QVERIFY(sheet);
        auto* gain=sliderFor(sheet,"gain");
        auto* samples=sliderFor(sheet,"samples");
        QVERIFY(gain && samples);
        QCOMPARE(gain->value(),7);
        QCOMPARE(samples->value(),9);
        const auto persisted=readSaved();
        QCOMPARE(persisted.controls.size(),std::size_t(1));
        QCOMPARE(persisted.controls.front().controls.size(),std::size_t(2));
        const auto& inputs=persisted.controls.front().controls;
        QVERIFY(inputs[0].value && inputs[1].value && inputs[1].staged);
        QCOMPARE(std::get<std::int64_t>(*inputs[0].value),7);
        QCOMPARE(std::get<std::int64_t>(*inputs[1].value),8);
        QCOMPARE(std::get<std::int64_t>(*inputs[1].staged),9);
        auto* run=sheet->findChild<QPushButton*>(QStringLiteral("implicitInteractiveRun"));
        QVERIFY(run && run->isEnabled());
        run->click();
        QTRY_COMPARE(ordinate(sheet,1),9.0);
        QCOMPARE(ordinate(sheet,0),7.0);
        QVERIFY(!QFile::exists(artifact));
    }

    auto edited=readSaved();
    edited.cells.front().source+="\ndisplay(\"source changed since the recorded result\");";
    QVERIFY(writeSheet(alteredPath,edited));
    MainWindow studio(false,nullptr,false);
    QString error;
    QVERIFY2(studio.openSourcePath(alteredPath,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    QVERIFY(!sliderFor(sheet,"gain"));
    QVERIFY(!sliderFor(sheet,"samples"));
    QVERIFY(!studio.isWorking());
}

void WorksheetTests::interactiveWorksheetCallbackPreservesViewport() {
    if (!interactiveToolboxAvailable()) QSKIP("The optional Interactive Controls and Animation Toolbox is absent.");
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const auto path=directory.filePath(QStringLiteral("control-viewport.pw"));
    worksheet::Worksheet document;
    document.id="control-viewport";
    std::string introduction;
    for (int line=0; line<65; ++line) introduction+="Earlier worksheet content.\n";
    document.cells.push_back({"introduction",introduction,worksheet::CellKind::Narrative,{}});
    document.cells.push_back({"live-control",R"p(
function void redraw(integer count) {
    figure(1);
    plot([0,1],[count,1]);
    display("Viewport sample",count);
    integer rows=12;
    if (count==4) { rows=26; }
    for (row=1:rows) { display("Detail row",row); }
}
integer count=4;
figure(1);
record panel=uipanel("viewport",1,options(placement="inline"));
uislider(panel,"count",count,options(min=0,max=10,step=1,update="release"));
uion(panel,@redraw);
uishow(panel);
redraw(count);
)p",worksheet::CellKind::Code,{}});
    QVERIFY(writeSheet(path,document));

    MainWindow studio(false,nullptr,false);
    studio.resize(900,620);
    studio.show();
    QSignalSpy finished(&studio,&MainWindow::workFinished);
    QString error;
    QVERIFY2(studio.openSourcePath(path,&error),qPrintable(error));
    auto* sheet=studio.currentWorksheet();
    QVERIFY(sheet);
    auto* surface=sheet->activeEditor();
    const auto caret=surface->textCursor().position();
    emit sheet->runRequested(true);
    QTRY_COMPARE(finished.size(),1);
    QCOMPARE(studio.problemCount(),0);

    auto* slider=sheet->findChild<QSlider*>(QStringLiteral("interactiveSlider"));
    QVERIFY(slider && slider->isEnabled());
    QCOMPARE(slider->value(),4);
    QToolButton* showPlot=nullptr;
    for (auto* button:sheet->findChildren<QToolButton*>())
        if (button->text()==QStringLiteral("Show Plot") || button->text()==QStringLiteral("Hide Plot"))
            showPlot=button;
    QVERIFY(showPlot);
    if (showPlot->text()==QStringLiteral("Show Plot")) showPlot->click();
    QCOMPARE(showPlot->text(),QStringLiteral("Hide Plot"));
    const auto plottedValue=[&]() -> double {
        const auto* figures=sheet->findChild<FigureManager*>(QStringLiteral("figureManager"));
        if (!figures) return -1.;
        const auto figure=figures->figureState(1);
        return figure && !figure->curves.empty() && !figure->curves.front().points.empty()
            ? figure->curves.front().points.front()[1] : -1.;
    };
    QCOMPARE(plottedValue(),4.0);
    auto* bar=surface->verticalScrollBar();
    const auto sliderY=[&] { return slider->mapTo(surface->viewport(),slider->rect().center()).y(); };
    QTRY_VERIFY(sliderY()>surface->viewport()->height());
    const int target=bar->value()+sliderY()-48;
    QTRY_VERIFY(bar->maximum()>=target && target>0);
    bar->setValue(target);
    QTRY_VERIFY(slider->isVisible() && surface->viewport()->rect().contains(
        slider->mapTo(surface->viewport(),slider->rect().center())));
    QCOMPARE(surface->textCursor().position(),caret);
    const int originalY=sliderY();
    const int tallMaximum=bar->maximum();

    slider->setSliderDown(true);
    slider->setValue(8);
    slider->setSliderDown(false);
    QTRY_COMPARE(plottedValue(),8.0);
    QTRY_VERIFY(bar->maximum()<tallMaximum);
    QVERIFY(bar->maximum()>=target);
    QCOMPARE(bar->value(),target);
    QCOMPARE(sliderY(),originalY);
    QCOMPARE(surface->textCursor().position(),caret);

    QTest::keyClick(slider,Qt::Key_Left);
    QTRY_COMPARE(plottedValue(),7.0);
    const auto labels=sheet->findChildren<QLabel*>();
    QVERIFY(std::ranges::any_of(labels,[](const QLabel* label) {
        return label->text().startsWith(QStringLiteral("Viewport sample")) &&
               label->text().trimmed().endsWith(QStringLiteral("7"));
    }));
    QCOMPARE(bar->value(),target);
    QCOMPARE(sliderY(),originalY);
}

void WorksheetTests::interactiveQueuePreservesOtherWorksheetAndRunOrder() {
    if (!interactiveToolboxAvailable()) QSKIP("The optional Interactive Controls and Animation Toolbox is absent.");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    ExecutionCoordinator coordinator;
    std::vector<WorkResult> ordinary;
    std::vector<InteractiveWorkResult> events;
    connect(&coordinator,&ExecutionCoordinator::finished,this,[&](const auto& result) { ordinary.push_back(result); });
    connect(&coordinator,&ExecutionCoordinator::interactiveFinished,this,[&](const auto& result) { events.push_back(result); });

    SourceSnapshot controlled;
    controlled.worksheetSession=QStringLiteral("panel-session");
    controlled.worksheetCell=QStringLiteral("panel-cell");
    controlled.worksheetDirectory=dir.path();
    controlled.source=R"(
function void show_values(real gain, integer count, integer active) {
    display("admitted",gain,count,active);
}
real gain=0.0;
integer count=3;
integer active=0;
figure(1);
record panel=uipanel("panel",1,options());
uislider(panel,"gain",gain,options(update="drag",min=0.0,max=1.0,step=0.1));
uislider(panel,"count",count,options(update="run",min=1,max=10,step=1));
uibutton(panel,"active",active,options(role="run"));
uion(panel,@show_values);
uishow(panel);
)";
    coordinator.submit(WorkKind::RunWorksheetAll,{controlled});
    QTRY_COMPARE(ordinary.size(),std::size_t(1));
    QVERIFY(!ordinary.back().cancelled);
    QVERIFY(ordinary.back().files.size()==1 && ordinary.back().files.front().execution);
    const auto& ready=*ordinary.back().files.front().execution;
    QVERIFY(ready.ok() && ready.uiPanels && ready.uiPanels->size()==1);
    const auto id=ready.uiPanels->front().id;

    bool gated=false;
    bool accepted=true;
    coordinator.setWorksheetValidator([&](quint64,const auto& source) {
        if (source.worksheetSession!=QStringLiteral("different-session") || gated) return true;
        // The Studio worker awaits this GUI-side export approval. Submit all
        // interactions while it cannot consume the queue, with no timer sleeps.
        gated=true;
        for (double gain:{0.2,0.8,1.0})
            accepted &= coordinator.submitInteractive(controlled,{id,{{"gain",gain}},"",runtime::UiInputKind::Change,{}});
        accepted &= coordinator.submitInteractive(controlled,
            {id,{{"count",std::int64_t{5}}},"active",runtime::UiInputKind::Run,{{"gain",1.0}}});
        accepted &= coordinator.submitInteractive(controlled,{id,{{"gain",0.7}},"",runtime::UiInputKind::Change,{}});
        accepted &= coordinator.submitInteractive(controlled,
            {id,{{"count",std::int64_t{6}}},"active",runtime::UiInputKind::Run,{{"gain",0.7}}});
        return true;
    });
    SourceSnapshot other;
    other.worksheetSession=QStringLiteral("different-session");
    other.worksheetCell=QStringLiteral("export-cell");
    other.worksheetDirectory=dir.path();
    other.source=R"(
figure(1);
plot([0,1],[0,1]);
exportgraphics("queue-gate.png",options(width_cm=12,height_cm=8,dpi=110));
)";
    coordinator.submit(WorkKind::RunWorksheetAll,{other});
    QTRY_COMPARE(ordinary.size(),std::size_t(2));
    QVERIFY(gated && accepted && !ordinary.back().cancelled);
    QVERIFY(ordinary.back().files.front().execution->ok());
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("queue-gate.png"))));
    QTRY_COMPARE(events.size(),std::size_t(4));
    const std::array<double,4> gains{1.0,1.0,0.7,0.7};
    const std::array<std::int64_t,4> counts{3,5,5,6};
    const std::array<std::int64_t,4> clicks{0,1,1,2};
    for (std::size_t n=0;n<events.size();++n) {
        const auto& result=events[n];
        QVERIFY(!result.cancelled && !result.superseded);
        QVERIFY(result.file.execution && result.file.execution->ok());
        QVERIFY(result.file.execution->uiPanels && result.file.execution->uiPanels->size()==1);
        const auto& controls=result.file.execution->uiPanels->front().controls;
        QVERIFY(controls.size()==3);
        QCOMPARE(std::get<double>(*controls[0].value),gains[n]);
        QCOMPARE(std::get<std::int64_t>(*controls[1].value),counts[n]);
        QCOMPARE(std::get<std::int64_t>(*controls[2].value),clicks[n]);
    }
}
