#include "offscreen_test_bootstrap.hpp"
#include <QtTest>
#include "ide/raster_plot_canvas.hpp"
#ifdef PENTA_TEST_CAD
#include "runtime/interpreter.hpp"
#endif
#include "ide/main_window.hpp"
#include "ide/document.hpp"
#include "ide/figure_manager.hpp"
#include "ide/desktop/desktop_shell.hpp"
#include "ide/workbook/workbook_document.hpp"
#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QDir>
#include <QDockWidget>
#include <QOpenGLWidget>
#include <QMenu>
#include <QPainter>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QThread>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace penta;
class RasterPresentationTests:public QObject {
    Q_OBJECT
private slots:
    void startupHasNoOpenGLWidget();
    void staleWorkerFramesAreRejected();
    void sceneCaptureAndRasterizationUseCorrectThreads();
    void resizeKeepsCachedGeometryAtNativeSize();
    void sustainedResizeRendersWhileDragging();
    void scriptPlotHasRasterPixelsAndRetainedData();
#ifdef PENTA_TEST_CAD
    void cadMeshesHaveVisibleEdges();
    void geometryProjectsReuseFigure();
    void multiphysicsProjectsDrawSolutions();
#endif
    void legendCanMoveWithoutCoveringTitleOrCaption();
    void captionsMoveOnlyAfterContextMenu();
    void plotContextVisibilityKeepsExplicitCaption();
    void plotGridsRenderAndExport_data();
    void plotGridsRenderAndExport();
    void compactPublicationPngPreservesVisiblePixels();
    void workbookActionsDoNotChangeHiddenSource();
};
void RasterPresentationTests::startupHasNoOpenGLWidget(){
    MainWindow window(false);QCOMPARE(window.findChildren<QOpenGLWidget*>().size(),0);
    QVERIFY(window.desktopShell());QVERIFY(window.findChild<QAction*>(QStringLiteral("interfaceRibbon")));
    QVERIFY(window.findChild<QAction*>(QStringLiteral("helpContext")));QVERIFY(window.findChild<QAction*>(QStringLiteral("dataOpenWorkbook")));
    QCOMPARE(window.figureManager()->figureCount(),0);QVERIFY(!window.isWorking());
    QVERIFY(window.findChild<QDockWidget*>(QStringLiteral("copilotDock"))->isHidden());
    QVERIFY(window.findChild<QDockWidget*>(QStringLiteral("figuresDock"))->isHidden());
    const auto artifacts=qEnvironmentVariable("PENTA_GUI_REBUILD_ARTIFACTS");
    if(!artifacts.isEmpty()){
        QVERIFY(QApplication::platformName()==QStringLiteral("offscreen"));
        QVERIFY(QDir().mkpath(artifacts));window.resize(1100,720);window.show();QApplication::processEvents();
        QVERIFY(window.grab().save(QDir(artifacts).filePath(QStringLiteral("classic-offscreen.png"))));
        window.findChild<QAction*>(QStringLiteral("interfaceRibbon"))->trigger();QApplication::processEvents();
        QVERIFY(window.grab().save(QDir(artifacts).filePath(QStringLiteral("ribbon-offscreen.png"))));
    }
}
void RasterPresentationTests::staleWorkerFramesAreRejected(){
    RasterPlotCanvas canvas;canvas.resize(120,90);auto requested=std::make_shared<std::atomic<int>>(0);
    canvas.setSceneProvider([requested](QSize size,double){const int generation=++*requested;return RasterPlotTask{[size,generation]{
        if(generation==1)QThread::msleep(35);
        QImage image(size,QImage::Format_ARGB32_Premultiplied);image.fill(generation==1?Qt::red:Qt::blue);return image;
    },std::make_shared<std::atomic_bool>(false),1024};});canvas.show();
    QTRY_VERIFY_WITH_TIMEOUT(requested->load()>0,2000);canvas.requestScene();
    QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),4000);QCOMPARE(canvas.cachedImage().pixelColor(10,10),QColor(Qt::blue));
}
void RasterPresentationTests::sceneCaptureAndRasterizationUseCorrectThreads(){
    RasterPlotCanvas canvas;canvas.resize(100,80);std::atomic_bool capturedOnGui{false},paintedOnWorker{false};
    canvas.setSceneProvider([&](QSize size,double){capturedOnGui=QThread::currentThread()==qApp->thread();return RasterPlotTask{[&,size]{paintedOnWorker=QThread::currentThread()!=qApp->thread();QImage image(size,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::white);return image;},{},1024};});
    canvas.show();QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),3000);QVERIFY(capturedOnGui);QVERIFY(paintedOnWorker);
}
void RasterPresentationTests::resizeKeepsCachedGeometryAtNativeSize(){
    RasterPlotCanvas canvas;
    canvas.resize(200,140);
    const QColor marker(191,24,116);
    canvas.setSceneProvider([marker](QSize size,double dpr){
        return RasterPlotTask{[size,dpr,marker]{
            QImage image(size,QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            const int side=qRound(30*dpr);
            {
                QPainter painter(&image);
                painter.fillRect(QRect((size.width()-side)/2,(size.height()-side)/2,side,side),marker);
            }
            return image;
        },{},1024};
    });
    canvas.show();
    QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),3000);
    const auto markerBounds=[&marker](const QImage& image){
        QRect bounds;
        for(int y=0;y<image.height();++y)
            for(int x=0;x<image.width();++x)
                if(image.pixelColor(x,y)==marker) bounds|=QRect(x,y,1,1);
        return bounds;
    };
    const auto before=markerBounds(canvas.grab().toImage());
    QVERIFY(before.width()>0);
    QCOMPARE(before.width(),before.height());

    // No event-loop wait here. The grab paints while the resized plot's worker
    // image is still unavailable, so it exercises the cached-frame fallback.
    canvas.resize(340,100);
    QVERIFY(!canvas.frameCurrent());
    const auto during=markerBounds(canvas.grab().toImage());
    QVERIFY(during.isValid());
    QVERIFY(std::abs(during.width()-before.width())<=1);
    QVERIFY(std::abs(during.height()-before.height())<=1);

    QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),3000);
    const auto frame=canvas.cachedImage().deviceIndependentSize();
    QVERIFY(std::abs(frame.width()-canvas.width())<=1);
    QVERIFY(std::abs(frame.height()-canvas.height())<=1);
    QCOMPARE(markerBounds(canvas.grab().toImage()).size(),before.size());
}

void RasterPresentationTests::sustainedResizeRendersWhileDragging(){
    const auto completed=std::make_shared<std::atomic<int>>(0);
    int captures=0;
    RasterPlotCanvas canvas;
    canvas.resize(200,140);
    canvas.setSceneProvider([&captures,completed](QSize size,double){
        ++captures;
        const auto cancelled=std::make_shared<std::atomic_bool>(false);
        return RasterPlotTask{[completed,cancelled,size]{
            // Model a scene that takes longer than two resize notifications.
            QThread::msleep(32);
            if(cancelled->load()) return QImage{};
            QImage image(size,QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            ++*completed;
            return image;
        },cancelled,1024};
    });
    canvas.show();
    QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),3000);
    const int initialCaptures=captures;
    const int initialCompletions=completed->load();
    constexpr int changes=40;
    for(int event=0;event<changes;++event){
        canvas.resize(201+2*event,141+event%7);
        canvas.resize(202+2*event,141+event%7);
        QTest::qWait(8);
        QVERIFY(RasterPlotCanvas::pendingSceneCount()<=1);
    }
    QVERIFY2(captures-initialCaptures>=3,"Resize events postponed scene capture until resizing stopped.");
    QVERIFY2(captures-initialCaptures<2*changes,"Each resize captured a separate scene instead of coalescing requests.");
    QVERIFY2(completed->load()>initialCompletions,"Resize events cancelled every in-flight paint.");

    QTRY_VERIFY_WITH_TIMEOUT(canvas.frameCurrent(),3000);
    const auto frame=canvas.cachedImage().deviceIndependentSize();
    QVERIFY(std::abs(frame.width()-canvas.width())<=1);
    QVERIFY(std::abs(frame.height()-canvas.height())<=1);
}

void RasterPresentationTests::scriptPlotHasRasterPixelsAndRetainedData(){
    MainWindow window(false);window.resize(1000,700);window.show();QString error;
    QVERIFY2(window.submitCommand(QStringLiteral("pentarnion p=1+i+2*j; figure(1); plot2(\"i\",\"j\",p);"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),8000);QCOMPARE(window.problemCount(),0);QCOMPARE(window.figureManager()->figureCount(),1);
    auto* canvas=window.findChild<RasterPlotCanvas*>(QStringLiteral("figureCanvas"));QVERIFY(canvas);
    connect(canvas,&RasterPlotCanvas::frameReady,&window,[canvas]{if(!canvas->renderError().isEmpty())qWarning()<<canvas->renderError();});
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),3000);const auto frame=canvas->cachedImage();QVERIFY(!frame.isNull());
    int blue=0;for(int y=0;y<frame.height();++y)for(int x=0;x<frame.width();++x){const auto c=frame.pixelColor(x,y);if(c.blue()>c.red()+30&&c.blue()>c.green()+10)++blue;}
    QVERIFY(blue>20);QCOMPARE(window.findChildren<QOpenGLWidget*>().size(),0);
    const auto original=window.figureManager()->figureState(1);QVERIFY(original);QCOMPARE(original->vectors.size(),std::size_t(1));
    window.resize(1010,710);QTRY_VERIFY_WITH_TIMEOUT(canvas->frameCurrent(),8000);
    const auto after=window.figureManager()->figureState(1);QVERIFY(std::ranges::equal(after->vectors.front().allCoefficients(),original->vectors.front().allCoefficients()));
    QVERIFY2(window.submitCommand(QStringLiteral("figure(2);plot2(\"i\",\"j\",p);"),&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),3000);
    QTemporaryDir output;QVERIFY(output.isValid());
    QVERIFY2(window.figureManager()->exportFigure(1,output.filePath(QStringLiteral("hidden-figure.png")),&error),qPrintable(error));
    QVERIFY(!QImage(output.filePath(QStringLiteral("hidden-figure.png"))).isNull());
    QVERIFY2(window.figureManager()->exportFigure(1,output.filePath(QStringLiteral("hidden-figure.svg")),&error),qPrintable(error));
    const auto artifacts=qEnvironmentVariable("PENTA_GUI_REBUILD_ARTIFACTS");
    if(!artifacts.isEmpty())QVERIFY(QImage(output.filePath(QStringLiteral("hidden-figure.png"))).save(QDir(artifacts).filePath(QStringLiteral("vector-export-offscreen.png"))));
    QVERIFY2(window.submitCommand(QStringLiteral("close(\"all\");"),&error),qPrintable(error));QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),3000);QCOMPARE(window.figureManager()->figureCount(),0);
}
#ifdef PENTA_TEST_CAD
void RasterPresentationTests::multiphysicsProjectsDrawSolutions() {
    FigureManager figures(nullptr,true);
    figures.resize(1120,700);
    figures.show();
    QSignalSpy errors(&figures,&FigureManager::error);
    const QDir source(QStringLiteral(PENTA_SOURCE_DIR "/examples/multiphysics"));
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString output=qEnvironmentVariable("PENTA_MP_GALLERY_OUTPUT",scratch.path());
    QVERIFY(QDir().mkpath(output));
    const QStringList interfaceProjects{"composite-thermal-sphere","two-compartment-diffusion",
        "selective-membrane","catalytic-interface","multilayer-conductor","core-shell-particle",
        "cell-with-nucleus","branched-cell-organelles"};
    const QStringList physicsProjects{"composite-heat-transfer","joule-busbar","temperature-dependent-resistor",
        "resistive-contact-heating","plate-capacitor","reactive-chamber","microfluidic-transport",
        "voltage-gated-membrane","general-and-coefficient-pde","quaternion-subdomains"};
    const QStringList studyProjects{"adaptive-heat-transfer","pulsed-joule-heating","stiff-reaction-diffusion",
        "consistent-electrothermal-start","voltage-clamp-membrane","threshold-controlled-heater",
        "stationary-to-transient","conductivity-sweep","simulation-restart","multiscale-cell"};
    const QStringList spatialProjects{"adaptive-perforated-plate","l-shaped-domain","adaptive-joule-heating",
        "adaptive-capacitor","multilayer-interface-refinement","adaptive-reaction-diffusion",
        "adaptive-spherical-shell","adaptive-quaternion-diffusion","adaptive-nuclear-transport","adaptive-branched-cell"};
    const QStringList higherOrderProjects{"quadratic-heat-transfer","quadratic-capacitor",
        "quadratic-convergence","curved-spherical-shell","curved-cylinder","quadratic-joule-heating",
        "mixed-order-reaction-diffusion","quadratic-quaternion-diffusion","curved-nuclear-transport",
        "curved-branched-cell"};
    const QStringList motionProjects{"moving-piston","oscillating-cylinder","deforming-mesh",
        "vibrating-cantilever","elastic-membrane","viscoelastic-relaxation",
        "turek-hron-fsi1","turek-hron-fsi2","compliant-microchannel",
        "pulsatile-elastic-tube","deforming-cell-transport","algebra-valued-moving-domain"};
    const QStringList builderProjects{"builder-heated-plate","builder-perforated-plate","builder-conducting-block","builder-layered-wall","builder-transient-heat","builder-load-sweep","builder-channel-flow","builder-solid-beam","builder-joule-heating","builder-slice","builder-weak-equation","builder-pulse",
        "builder-sphere","builder-window","builder-assembly","builder-move","builder-rotate","builder-scale",
        "ion-equilibrium","ion-membrane-diffusion","ion-double-layer","ion-electroosmosis",
        "membrane-passive","membrane-voltage-clamp","membrane-action-potential","membrane-markov",
        "cell-nuclear-calcium","cell-branched-kinetics","cell-electrodiffusion","cell-osmotic-swelling"};
    const QStringList weakProjects{"weak-poisson","global-mean-constraint","bulk-surface-diffusion","membrane-dae","nonmatching-heat-exchange","nonlocal-feedback","anisotropic-conduction","tabulated-conductivity","quaternion-weak-reaction","nonlinear-continuation","matrix-free-diffusion","manufactured-convergence"};
    const QStringList flowProjects{"plane-poiseuille-flow","couette-flow","circular-pipe-flow",
        "lid-driven-cavity","flow-around-cylinder","transient-vortex-shedding",
        "microfluidic-mixer","heated-microchannel","natural-convection-cavity",
        "flow-around-sphere","perfusion-around-branched-cell","flow-induced-cell-deformation"};
    const QStringList mechanicsProjects{"cantilever-beam","perforated-plate-stress","pressurised-cylinder",
        "pressurised-spherical-shell","composite-elastic-block","nearly-incompressible-solid",
        "thermal-expansion","bimetallic-strip","electrothermal-actuator",
        "chemical-swelling","hyperelastic-compression","deformable-cell-with-nucleus"};
    const auto projects=QStringList{"multilayer-slab","thermal-contact","joule-heating","conducting-block",
        "nonlinear-diffusion","coupled-reaction-diffusion","nonuniform-joule","electrothermal-feedback",
        "transient-heat","transient-reaction","membrane-exchange","surface-diffusion"}+interfaceProjects+physicsProjects+studyProjects+spatialProjects+higherOrderProjects+mechanicsProjects+flowProjects+motionProjects+weakProjects+builderProjects;
    QCOMPARE(projects.size(),138);
    QHash<QString,QString> scripts;
    const auto folders=QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks;
    for (const auto& topic:source.entryList(folders)) {
        const QDir group(source.filePath(topic));
        for (const auto& name:group.entryList(folders)) {
            QVERIFY2(!scripts.contains(name),qPrintable(name));
            scripts.insert(name,group.filePath(name+"/"+name+".p"));
        }
    }
    QCOMPARE(scripts.size(),projects.size());
    for (const auto& name:projects) {
        QFile file(scripts.value(name));
        QVERIFY2(file.open(QIODevice::ReadOnly),qPrintable(file.fileName()));
        runtime::ExecutionOptions opts;
        opts.dataDirectory=QDir(scratch.path()).filesystemPath();
        const auto run=runtime::execute(file.readAll().toStdString(),{},opts);
        std::string problem=name.toStdString();
        for(const auto& d:run.analysis.diagnostics) problem+=" "+d.message;
        for(const auto& d:run.runtimeDiagnostics) problem+=" "+d.message;
        QVERIFY2(run.ok(),problem.c_str());
        if (name=="simulation-restart")
            QVERIFY(!QFileInfo::exists(QDir(scratch.path()).filePath("interrupted-reaction.mpstate")));
        figures.apply(run.figureActions);
        QVERIFY2(errors.isEmpty(),qPrintable(name+" "+errors.value(0).value(0).toString()));
        const auto state=figures.figureState(1);
        QVERIFY(state);
        const bool interfaceStudy=interfaceProjects.contains(name) || physicsProjects.contains(name) ||
                                  studyProjects.contains(name) || spatialProjects.contains(name) ||
                                  higherOrderProjects.contains(name) || mechanicsProjects.contains(name) || flowProjects.contains(name) || motionProjects.contains(name) || weakProjects.contains(name);
        const bool cellular=builderProjects.contains(name) && !name.startsWith("builder-");
        const bool pair=cellular || interfaceStudy || (builderProjects.contains(name) && (builderProjects.indexOf(name)<6 || name=="builder-joule-heating")) || name=="joule-heating" || name=="coupled-reaction-diffusion" ||
                        name=="nonuniform-joule" || name=="electrothermal-feedback" ||
                        name=="transient-heat" || name=="transient-reaction" ||
                        name=="membrane-exchange" || name=="surface-diffusion";
        QCOMPARE(state->rows,1);
        QCOMPARE(state->columns,pair?2:1);
        if (builderProjects.contains(name)) {
            QCOMPARE(state->subplots.size(),std::size_t(pair?2:1));
            for (const auto& panel:state->subplots) {
                QVERIFY2(!panel.title.isEmpty(),qPrintable(name));
                QVERIFY2((panel.mesh && !panel.mesh->points.empty()) || !panel.curves.empty(),qPrintable(name));
            }
        }
        if (interfaceStudy) {
            QCOMPARE(state->subplots.size(),std::size_t(2));
            const auto& left=state->subplots[0];
            const auto& right=state->subplots[1];
            QVERIFY2(!left.title.isEmpty() && !right.title.isEmpty(),qPrintable(name));
            QVERIFY2(left.mesh && !left.mesh->points.empty() && !left.mesh->triangles.empty(),qPrintable(name));
            if (name!="composite-thermal-sphere")
                QCOMPARE(left.mesh->scalars.size(),left.mesh->points.size());
            if (name=="deforming-mesh") {
                QVERIFY(right.mesh && right.mesh->triangles.size()>left.mesh->triangles.size());
            } else if (name=="compliant-microchannel") {
                QVERIFY(right.mesh && !right.mesh->triangles.empty());
            } else QVERIFY2(!right.curves.empty(),qPrintable(name));
            if (name=="oscillating-cylinder")
                QVERIFY(!QFileInfo::exists(QDir(scratch.path()).filePath("oscillating-cylinder.mp4")));
            for (const auto& curve:right.curves) QVERIFY2(curve.points.size()>=2,qPrintable(name));
            if (name=="transient-vortex-shedding") {
                QCOMPARE(right.curves.front().points.size(),std::size_t(21));
                QVERIFY(!QFileInfo::exists(QDir(scratch.path()).filePath("cylinder-wake.mp4")));
            }
            if (name=="perfusion-around-branched-cell" || name=="circular-pipe-flow")
                for (const auto& point:left.mesh->points) QCOMPARE(point[2],0.0);
            if (mechanicsProjects.contains(name)) {
                QCOMPARE(right.curves.size(),std::size_t(name=="nearly-incompressible-solid"?3:2));
                for (const auto& curve:right.curves)
                    QCOMPARE(curve.points.size(),right.curves.front().points.size());
                // The optional movie must never run during a standard example.
                if (name=="bimetallic-strip")
                    QVERIFY(!QFileInfo::exists(QDir(scratch.path()).filePath("bimetallic-strip.mp4")));
            }
            // Every convergence abscissa represents a new global mesh.
            if (name=="adaptive-perforated-plate" || name=="l-shaped-domain" || name=="adaptive-capacitor") {
                const auto& trend=right.curves.front().points;
                for (std::size_t i=1;i<trend.size();++i)
                    QVERIFY2(trend[i][0]>trend[i-1][0],qPrintable(name));
            }
            // The step diagnostic includes internal steps between the five snapshots.
            if (name=="adaptive-heat-transfer")
                QVERIFY(right.curves.front().points.size()>4);
            if (name=="quadratic-convergence") {
                QCOMPARE(right.curves.size(),std::size_t(2));
                for (const auto& c:right.curves) QCOMPARE(c.points.size(),std::size_t(3));
            }
            if (name=="mixed-order-reaction-diffusion") {
                QCOMPARE(right.curves.size(),std::size_t(3));
                for (const auto& c:right.curves) QCOMPARE(c.points.size(),std::size_t(21));
            }
            if (name=="quadratic-quaternion-diffusion")
                QCOMPARE(right.curves.size(),std::size_t(4));
            if (name=="conductivity-sweep") {
                QCOMPARE(right.curves.size(),std::size_t(2));
                for (const auto& curve:right.curves) QCOMPARE(curve.points.size(),std::size_t(29));
            }
        }
        runtime::FigureExportOptions style;
        style.overwrite=true;
        style.widthCm=pair?26:16;
        style.heightCm=pair?9:12;
        style.dpi=110;
        style.compactLayout=true;
        QString error;
        const auto path=QDir(output).filePath(name+".png");
        QVERIFY2(figures.exportFigure(1,path,style,&error),qPrintable(error));
        const QImage image(path);
        QVERIFY(!image.isNull());
        // Also require rendered pixels in each expected panel.
        int count[2]{};
        for (int y=0;y<image.height();y+=2) for (int x=0;x<image.width();x+=2) {
            const auto pixel=image.pixelColor(x,y);
            if (pixel.saturation()>85 && pixel.value()>60) ++count[pair && x>=image.width()/2];
        }
        // Line charts occupy fewer pixels than coloured finite element faces.
        const int leftMin=(name=="transient-reaction" || (cellular && !state->subplots.front().curves.empty()))?100:900;
        const int rightMin=(interfaceStudy || (builderProjects.contains(name) && pair && !state->subplots[1].curves.empty()) || name=="transient-reaction" || name=="membrane-exchange")?100:900;
        QVERIFY2(count[0]>leftMin && (!pair || count[1]>rightMin),qPrintable(name));
    }
}

void RasterPresentationTests::geometryProjectsReuseFigure() {
    // Retain the desktop figure manager between independent Run File invocations.
    FigureManager figures(nullptr,true);
    figures.resize(1150,800);
    figures.show();
    QSignalSpy errors(&figures,&FigureManager::error);
    const auto other=runtime::execute("figure(2); title(\"Keep me\");");
    QVERIFY(other.ok());
    figures.apply(other.figureActions);
    const QDir source(QStringLiteral(PENTA_SOURCE_DIR "/examples/geometry-and-meshing"));
    QStringList projects{"profile-modelling","perforated-plate","partitioned-domains","perforated-plate"};
    // A maintainer can regenerate the gallery from the same rendering path.
    const auto gallery=qEnvironmentVariable("PENTA_CAD_GALLERY_OUTPUT");
    if(!gallery.isEmpty()) {
        QVERIFY(QDir().mkpath(gallery));
        for(const auto& name:source.entryList(QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name))
            if(!projects.contains(name) && source.exists(name+"/project.pprj")) projects.append(name);
    }
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    for(const auto& name:projects) {
        const QString filename=name+".p";
        QFile script(source.filePath(name+"/"+filename));
        QVERIFY2(script.open(QIODevice::ReadOnly),qPrintable(script.fileName()));
        const auto body=script.readAll();
        const auto folder=scratch.filePath(name);
        QVERIFY(QDir().mkpath(folder));
        const auto path=QDir(folder).filePath(filename);
        if(!QFile::exists(path)) QVERIFY(script.copy(path));
        language::AnalysisOptions analysis;
        analysis.sourceDirectory=QDir(folder).filesystemPath();
        const auto identity=QFileInfo(path).filesystemFilePath();
        const auto utf8=identity.generic_u8string();
        analysis.sourceIdentity.assign(utf8.begin(),utf8.end());
        runtime::ExecutionOptions opts;
        opts.dataDirectory=analysis.sourceDirectory;
        opts.odeCacheDirectory=opts.dataDirectory/".penta-cache"/"odes";
        opts.odeProjectLibrary=runtime::documentNativeLibraryForSource(identity);
        const auto run=runtime::execute(body.toStdString(),analysis,opts);
        std::string problem=name.toStdString();
        for(const auto& d:run.analysis.diagnostics) problem+=" "+d.message;
        for(const auto& d:run.runtimeDiagnostics) problem+=" "+d.message;
        QVERIFY2(run.ok(),problem.c_str());
        figures.apply(run.figureActions);
        QVERIFY2(errors.isEmpty(),qPrintable(name+" "+errors.value(0).value(0).toString()));
        const auto state=figures.figureState(1);
        QVERIFY(state);
        const bool profiles=name=="profile-modelling", plate=name=="perforated-plate";
        QCOMPARE(state->rows,profiles?2:1);
        QCOMPARE(state->columns,(profiles || plate)?2:1);
        if(plate) {
            QCOMPARE(state->subplots.size(),std::size_t(2));
            QCOMPARE(state->subplots[0].title,QStringLiteral("Refined triangular mesh"));
            QCOMPARE(state->subplots[1].title,QStringLiteral("Steady temperature"));
        }
        const auto retained=figures.figureState(2);
        QVERIFY(retained);
        QCOMPARE(retained->title,QStringLiteral("Keep me"));
        if(gallery.isEmpty()) continue;
        runtime::FigureExportOptions style;
        style.overwrite=true;
        style.widthCm=plate?26:18;
        style.heightCm=plate?10:14;
        style.dpi=135;
        style.compactLayout=true;
        QString error;
        const auto file=QDir(gallery).filePath(name+".png");
        QVERIFY2(figures.exportFigure(1,file,style,&error),qPrintable(error));
        QVERIFY(!QImage(file).isNull());
    }
}

void RasterPresentationTests::cadMeshesHaveVisibleEdges() {
    MainWindow window(false);
    window.resize(1250,760);
    window.show();
    QString error;
    const auto command=QStringLiteral(R"p(
record cut=caddifference(cadrectangle(0,0,2,1.8),caddisk(1,0.9,0.38));
record part=cadextrude(cut,0,0,0.45);
record planar=cadmesh(cut,0.18,options(refine_box=[0.45,0.35,-0.1,1.55,1.45,0.1,0.08]));
record filled=cadmesh(part,0.19);
figure(1);
subplot(1,2,1);
cadplot(planar);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.4));
title("Local refinement around a hole");
subplot(1,2,2);
cadplot(filled);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.4));
title("Boundary of the tetrahedral mesh");
figcamera(1,2,options(azimuth=-36,elevation=50));
)p");
    QVERIFY2(window.submitCommand(command,&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),20000);
    QCOMPARE(window.problemCount(),0);
    QCOMPARE(window.figureManager()->figureCount(),1);
    QTemporaryDir output;
    QVERIFY(output.isValid());
    runtime::FigureExportOptions options;
    options.widthCm=24;
    options.heightCm=10;
    options.dpi=150;
    options.compactLayout=true;
    const auto file=output.filePath(QStringLiteral("cad-mesh.png"));
    QVERIFY2(window.figureManager()->exportFigure(1,file,options,&error),qPrintable(error));
    QImage preview(file);
    QVERIFY(!preview.isNull());
    const auto artifacts=qEnvironmentVariable("PENTA_CAD_TEST_ARTIFACTS");
    if(!artifacts.isEmpty()) QVERIFY(preview.save(QDir(artifacts).filePath(QStringLiteral("cad-mesh.png"))));
    // Visible element edges must survive the detached raster scene on both panels.
    int edges[2]{};
    for(int y=0;y<preview.height();++y) for(int x=0;x<preview.width();++x) {
        const auto c=preview.pixelColor(x,y);
        if(c.red()<50 && c.green()>40 && c.green()<90 && c.blue()>c.red()+42)
            ++edges[x>=preview.width()/2];
    }
    QVERIFY(edges[0]>400);
    QVERIFY(edges[1]>400);
    QVERIFY2(window.figureManager()->exportFigure(1,output.filePath(QStringLiteral("cad-mesh.svg")),&error),qPrintable(error));
}
#endif

void RasterPresentationTests::legendCanMoveWithoutCoveringTitleOrCaption() {
    using namespace penta::runtime;
    FigureManager figures(nullptr,true);
    figures.resize(720,530);
    figures.show();

    FigureAction plot;
    plot.kind=FigureActionKind::Plot;
    plot.dimensions=2;
    plot.axes={-1,-1,-1};
    plot.algebraId="A_gamma_v1";
    plot.curves.push_back({{{0,.14,0},{1,.15,0}},"Curve 1"});
    FigureAction title;
    title.kind=FigureActionKind::SetTitle;
    title.latex=false;
    title.text="A long figure title beside a legend";
    FigureAction caption;
    caption.kind=FigureActionKind::SetCaption;
    caption.latex=false;
    caption.text="The legend leaves this footer clear";
    FigureAction style;
    style.kind=FigureActionKind::ConfigurePlot;
    style.plotStyle.emplace();
    style.plotStyle->legendLabels=std::vector<std::string>{"$\\ell$"};
    style.plotStyle->legendFontSize=16.;
    style.plotStyle->colors=std::vector<std::array<double,3>>{{{.82,0,.82}}};
    style.plotStyle->limitsSet={true,true,false};
    style.plotStyle->limits={AxisLimits{0,1},AxisLimits{0,1},{}};
    figures.apply({plot,title,caption,style});

    auto* canvas=figures.findChild<RasterPlotCanvas*>(QStringLiteral("figureCanvas"));
    QVERIFY(canvas);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto swatch=[](const QImage& image,int first,int end) {
        QRect bounds;
        for(int y=std::max(0,first);y<std::min(end,image.height());++y)
            for(int x=0;x<image.width();++x) {
                const QColor color=image.pixelColor(x,y);
                if(color.red()>150&&color.blue()>150&&color.green()<95)bounds|=QRect(x,y,1,1);
            }
        return bounds;
    };
    const auto screenPoint=[canvas](QPoint pixel){return (QPointF(pixel)/canvas->devicePixelRatioF()).toPoint();};
    const auto initial=canvas->cachedImage();
    const QRect initialLegend=swatch(initial,0,initial.height()/3);
    QVERIFY(initialLegend.isValid());
    QVERIFY(initialLegend.top()>28*canvas->devicePixelRatioF());
    const QPoint from=screenPoint(initialLegend.center());
    const QPoint to(canvas->width()/2,canvas->height()*2/5);
    QTest::mouseMove(canvas,from);
    QCOMPARE(canvas->cursor().shape(),Qt::OpenHandCursor);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(canvas,to);
    QCOMPARE(canvas->cursor().shape(),Qt::ClosedHandCursor);
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,to);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto dragged=canvas->cachedImage();
    QVERIFY(!swatch(dragged,0,dragged.height()/3).isValid());
    const auto moved=swatch(dragged,dragged.height()/3,dragged.height()/2);
    QVERIFY(moved.isValid());
    QVERIFY((screenPoint(moved.center())-to).manhattanLength()<9);
    QCOMPARE(swatch(initial,initial.height()*2/3,initial.height()),
             swatch(dragged,dragged.height()*2/3,dragged.height()));

    QTemporaryDir output;
    QVERIFY(output.isValid());
    QString reason;
    const auto png=output.filePath(QStringLiteral("dragged-legend.png"));
    QVERIFY2(figures.exportFigure(1,png,&reason),qPrintable(reason));
    const QImage exported(png);
    QVERIFY(!exported.isNull());
    QCOMPARE(swatch(exported,exported.height()/3,exported.height()/2),moved);
    const auto svg=output.filePath(QStringLiteral("dragged-legend.svg"));
    QVERIFY2(figures.exportFigure(1,svg,&reason),qPrintable(reason));
    QFile vectorFile(svg);
    QVERIFY(vectorFile.open(QIODevice::ReadOnly));
    QVERIFY(vectorFile.readAll().contains("#d100d1"));

    FigureExportOptions printOptions;
    printOptions.widthCm=16;
    printOptions.heightCm=12;
    printOptions.dpi=240;
    const auto printPng=output.filePath(QStringLiteral("print-legend.png"));
    QVERIFY2(figures.exportFigure(1,printPng,printOptions,&reason),qPrintable(reason));
    const QImage printImage(printPng);
    QCOMPARE(printImage.size(),QSize(qRound(16*240/2.54),qRound(12*240/2.54)));
    QCOMPARE(printImage.dotsPerMeterX(),qRound(240/.0254));
    QVERIFY(QFileInfo(printPng).size()<printImage.width()*printImage.height());

    figures.resize(390,650);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto narrow=canvas->cachedImage();
    const auto narrowLegend=swatch(narrow,narrow.height()/3,narrow.height()/2);
    QVERIFY(narrowLegend.isValid());
    const auto narrowPrint=output.filePath(QStringLiteral("narrow-print-legend.png"));
    QVERIFY2(figures.exportFigure(1,narrowPrint,printOptions,&reason),qPrintable(reason));
    QCOMPARE(QImage(narrowPrint),printImage);
    QTest::mouseDClick(canvas,Qt::LeftButton,Qt::NoModifier,screenPoint(narrowLegend.center()));
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto reset=canvas->cachedImage();
    QVERIFY(swatch(reset,0,reset.height()/3).isValid());
    QVERIFY(!swatch(reset,reset.height()/3,reset.height()/2).isValid());
}

void RasterPresentationTests::captionsMoveOnlyAfterContextMenu() {
    using namespace penta::runtime;
    FigureManager figures(nullptr,true);
    figures.resize(710,520);
    figures.show();

    FigureAction plot;
    plot.kind=FigureActionKind::Plot;
    plot.dimensions=2;
    plot.axes={-1,-1,-1};
    plot.algebraId="A_gamma_v1";
    plot.curves.push_back({{{0,0,0},{1,1,0}},"Curve"});
    FigureAction caption;
    caption.kind=FigureActionKind::SetCaption;
    caption.text="A caption to place";
    FigureAction style;
    style.kind=FigureActionKind::ConfigurePlot;
    style.plotStyle.emplace();
    style.plotStyle->legendVisible=false;
    figures.apply({plot,caption,style});

    auto* canvas=figures.findChild<RasterPlotCanvas*>(QStringLiteral("figureCanvas"));
    QVERIFY(canvas);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const double ratio=canvas->devicePixelRatioF();
    const auto toLogical=[ratio](QPoint pixels){return (QPointF(pixels)/ratio).toPoint();};
    const auto ink=[](const QImage& image,QRect area,bool context=false) {
        QRect result;
        area=area.intersected(image.rect());
        for(int y=area.top();y<=area.bottom();++y)
            for(int x=area.left();x<=area.right();++x) {
                const auto pixel=image.pixelColor(x,y);
                const auto gray=pixel.red();
                if(gray==pixel.green()&&gray==pixel.blue()&&(context?gray>=25&&gray<=48:gray<20))
                    result|=QRect(x,y,1,1);
            }
        return result;
    };
    const auto footer=[ratio](const QImage& image) {
        const int extent=qRound(19*ratio);
        return QRect(image.width()/4,image.height()-extent,image.width()/2,extent);
    };
    const auto menuAt=[canvas](QPoint point) {
        QContextMenuEvent menu(QContextMenuEvent::Mouse,point,canvas->mapToGlobal(point));
        QApplication::sendEvent(canvas,&menu);
        for(auto* popup:canvas->findChildren<QMenu*>(QStringLiteral("plotCaptionContextMenu")))
            if(popup->isVisible())return popup;
        return static_cast<QMenu*>(nullptr);
    };
    const auto choose=[](QMenu* menu,const QString& name) {
        auto* action=menu->findChild<QAction*>(name);
        if(!action||!action->isEnabled())return false;
        // The offscreen platform cannot grab input for popup menus.
        action->trigger();
        menu->hide();
        return true;
    };
    const auto original=canvas->cachedImage();
    const auto initialCaption=ink(original,footer(original));
    QVERIFY(initialCaption.isValid());
    const auto from=toLogical(initialCaption.center());
    const QPoint destination(canvas->width()/2,canvas->height()/3);

    QTest::mouseMove(canvas,from);
    QCOMPARE(canvas->cursor().shape(),Qt::ArrowCursor);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(canvas,destination);
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,destination);
    QCOMPARE(canvas->cachedImage(),original);

    auto* menu=menuAt(from);
    QVERIFY(menu);
    QVERIFY(choose(menu,QStringLiteral("moveCaption")));
    QTRY_COMPARE(canvas->cursor().shape(),Qt::SizeAllCursor);
    QTest::mouseMove(canvas,destination);
    QTest::keyClick(canvas,Qt::Key_Escape);
    QCOMPARE(canvas->cursor().shape(),Qt::ArrowCursor);
    QCOMPARE(canvas->cachedImage(),original);

    menu=menuAt(from);
    QVERIFY(menu);
    QVERIFY(choose(menu,QStringLiteral("moveCaption")));
    QTRY_COMPARE(canvas->cursor().shape(),Qt::SizeAllCursor);
    QTest::mousePress(canvas,Qt::LeftButton,Qt::NoModifier,from);
    QTest::mouseMove(canvas,destination);
    QTest::mouseRelease(canvas,Qt::LeftButton,Qt::NoModifier,destination);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto placed=canvas->cachedImage();
    const auto center=(QPointF(destination)*ratio).toPoint();
    const QRect target(center-QPoint(105,17),QSize(210,34));
    const auto moved=ink(placed,target);
    QVERIFY(moved.isValid());
    QVERIFY((toLogical(moved.center())-destination).manhattanLength()<10);
    QVERIFY(!ink(placed,footer(placed)).isValid());

    QTemporaryDir output;
    QVERIFY(output.isValid());
    QString reason;
    const auto png=output.filePath(QStringLiteral("moved-caption.png"));
    QVERIFY2(figures.exportFigure(1,png,&reason),qPrintable(reason));
    QCOMPARE(ink(QImage(png),target),moved);

    figures.resize(570,640);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto resized=canvas->cachedImage();
    const QRect resizedTarget(resized.width()/4,resized.height()/5,resized.width()/2,resized.height()/3);
    const auto resizedCaption=ink(resized,resizedTarget);
    QVERIFY(resizedCaption.isValid());
    menu=menuAt(toLogical(resizedCaption.center()));
    QVERIFY(menu);
    QVERIFY(choose(menu,QStringLiteral("resetCaptionPosition")));
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto reset=canvas->cachedImage();
    QVERIFY(ink(reset,footer(reset)).isValid());

    const QRect contextFooter(0,reset.height()-56,reset.width()/4,44);
    const auto contextCaption=ink(reset,contextFooter,true);
    QVERIFY(contextCaption.isValid());
    menu=menuAt(toLogical(contextCaption.center()));
    QVERIFY(menu);
    QVERIFY(choose(menu,QStringLiteral("moveCaption")));
    QTRY_COMPARE(canvas->cursor().shape(),Qt::SizeAllCursor);
    const QPoint contextDestination(canvas->width()/2,canvas->height()/2);
    QTest::mouseClick(canvas,Qt::LeftButton,Qt::NoModifier,contextDestination);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto contextMoved=canvas->cachedImage();
    QVERIFY(ink(contextMoved,footer(contextMoved)).isValid());
    QVERIFY(!ink(contextMoved,contextFooter,true).isValid());
    const auto contextCenter=(QPointF(contextDestination)*ratio).toPoint();
    QVERIFY(ink(contextMoved,QRect(contextCenter-QPoint(80,15),QSize(160,30)),true).isValid());
    QTRY_VERIFY(canvas->findChildren<QMenu*>(QStringLiteral("plotCaptionContextMenu")).isEmpty());
}

void RasterPresentationTests::plotContextVisibilityKeepsExplicitCaption() {
    using namespace penta::runtime;
    FigureManager figures(nullptr,true);
    figures.resize(710,520);
    figures.show();

    FigureAction plot;
    plot.kind=FigureActionKind::Plot;
    plot.dimensions=2;
    plot.axes={-1,-1,-1};
    plot.algebraId="A_gamma_v1";
    plot.curves.push_back({{{0,0,0},{1,1,0}},"Curve"});
    FigureAction caption;
    caption.kind=FigureActionKind::SetCaption;
    caption.text="Custom caption";
    figures.apply({plot,caption});

    auto* canvas=figures.findChild<RasterPlotCanvas*>(QStringLiteral("figureCanvas"));
    QVERIFY(canvas);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const double ratio=canvas->devicePixelRatioF();
    const auto visible=canvas->cachedImage();
    const QRect contextArea(0,visible.height()-qRound(58*ratio),visible.width()/4,qRound(43*ratio));
    const QRect captionArea(visible.width()/4,visible.height()-qRound(19*ratio),visible.width()/2,qRound(19*ratio));
    const auto hasText=[](const QImage& image,QRect area) {
        area=area.intersected(image.rect());
        for(int y=area.top();y<=area.bottom();++y)
            for(int x=area.left();x<=area.right();++x) {
                const auto pixel=image.pixelColor(x,y);
                if(pixel.red()<48&&pixel.red()==pixel.green()&&pixel.red()==pixel.blue())return true;
            }
        return false;
    };
    QVERIFY(hasText(visible,contextArea));
    QVERIFY(hasText(visible,captionArea));

    FigureAction visibility;
    visibility.kind=FigureActionKind::ConfigurePlot;
    visibility.plotStyle.emplace();
    visibility.plotStyle->contextVisible=false;
    figures.apply({visibility});
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto hidden=canvas->cachedImage();
    QVERIFY(!hasText(hidden,contextArea));
    QCOMPARE(hidden.copy(captionArea),visible.copy(captionArea));

    QTemporaryDir output;
    QVERIFY(output.isValid());
    const auto path=output.filePath(QStringLiteral("hidden-context.png"));
    QString reason;
    QVERIFY2(figures.exportFigure(1,path,&reason),qPrintable(reason));
    const QImage exported(path);
    QVERIFY(!exported.isNull());
    QVERIFY(!hasText(exported,contextArea));
    QVERIFY(hasText(exported,captionArea));

    visibility.plotStyle->contextVisible=true;
    figures.apply({visibility});
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    QVERIFY(hasText(canvas->cachedImage(),contextArea));
}

void RasterPresentationTests::plotGridsRenderAndExport_data() {
    QTest::addColumn<int>("dimensions");
    QTest::newRow("XY axes")<<2;
    QTest::newRow("rotated 3D axes")<<3;
}

void RasterPresentationTests::plotGridsRenderAndExport() {
    QFETCH(int,dimensions);
    using namespace penta::runtime;
    QTemporaryDir output;
    QVERIFY(output.isValid());
    FigureManager figures(nullptr,true);
    figures.resize(720,520);
    figures.show();

    FigureAction plot;
    plot.kind=FigureActionKind::Plot;
    plot.dimensions=dimensions;
    plot.axes={-1,-1,-1};
    plot.algebraId="A_gamma_v1";
    plot.gamma=1;
    if(dimensions==2){
        plot.curves.push_back({{{1,2,0},{4,7,0},{7,3,0},{9,5,0}},"Sample curve"});
    }else{
        PlotMesh surface;
        surface.label="Wireframe surface";
        constexpr std::uint32_t width=33;
        for(std::uint32_t row=0;row<width;++row)
            for(std::uint32_t column=0;column<width;++column){
                const double x=24.0*column/(width-1),y=24.0*row/(width-1);
                const double z=8*std::exp(-(std::pow((x-9)/6,2)+std::pow((y-13)/6,2)))
                    -6*std::exp(-(std::pow((x-17)/4,2)+std::pow((y-10)/5,2)));
                surface.points.push_back({x,y,z});
                surface.scalars.push_back(z);
                const auto index=width*row+column;
                if(column) surface.segments.push_back({index-1,index});
                if(row) surface.segments.push_back({index-width,index});
            }
        plot.mesh=std::move(surface);
    }

    FigureAction style;
    style.kind=FigureActionKind::ConfigurePlot;
    style.plotStyle.emplace();
    style.plotStyle->legendVisible=false;
    style.plotStyle->limitsSet={true,true,dimensions==3};
    style.plotStyle->limits={AxisLimits{0,dimensions==3?25.:10.},AxisLimits{0,dimensions==3?25.:10.},AxisLimits{-8,10}};
    style.plotStyle->lineWidth=dimensions==3?1.:2.;
    figures.apply({plot,style});
    auto* canvas=figures.findChild<RasterPlotCanvas*>(QStringLiteral("figureCanvas"));
    QVERIFY(canvas);
    QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
    const auto initialSize=canvas->cachedImage().size();
    for(const QSize size:{QSize(1020,420),QSize(520,650),QSize(720,520)}){
        const auto before=canvas->cachedImage().size();
        figures.resize(size);
        QTRY_VERIFY2_WITH_TIMEOUT(canvas->frameCurrent(),qPrintable(canvas->renderError()),5000);
        QVERIFY(canvas->cachedImage().size()!=before);
        const auto drawn=canvas->cachedImage().deviceIndependentSize();
        QVERIFY(std::abs(drawn.width()-canvas->width())<=1);
        QVERIFY(std::abs(drawn.height()-canvas->height())<=1);
    }
    const auto gridOn=canvas->cachedImage();
    QCOMPARE(gridOn.size(),initialSize);

    FigureExportOptions options;
    options.widthCm=16;
    options.heightCm=12;
    options.dpi=100;
    QString error;
    const auto onPath=output.filePath(QStringLiteral("grid-on.svg"));
    QVERIFY2(figures.exportFigure(1,onPath,options,&error),qPrintable(error));
    QFile onFile(onPath);
    QVERIFY(onFile.open(QIODevice::ReadOnly));
    const auto svg=onFile.readAll();
    QVERIFY(svg.contains("#d7dce0"));

    FigureAction grid;
    grid.kind=FigureActionKind::ConfigurePlot;
    grid.plotStyle.emplace();
    grid.plotStyle->gridVisible=false;
    figures.apply({grid});
    QTRY_VERIFY_WITH_TIMEOUT(canvas->frameCurrent(),5000);
    const auto gridOff=canvas->cachedImage();
    QVERIFY(gridOn!=gridOff);
    const auto offPath=output.filePath(QStringLiteral("grid-off.svg"));
    QVERIFY2(figures.exportFigure(1,offPath,options,&error),qPrintable(error));
    QFile offFile(offPath);
    QVERIFY(offFile.open(QIODevice::ReadOnly));
    QVERIFY(!offFile.readAll().contains("#d7dce0"));

    const auto artifacts=qEnvironmentVariable("PENTA_GRID_ARTIFACTS");
    if(!artifacts.isEmpty()){
        QVERIFY(QDir().mkpath(artifacts));
        QVERIFY(gridOn.save(QDir(artifacts).filePath(QStringLiteral("axes-grid-%1d.png").arg(dimensions))));
    }
    if(dimensions==3){
        grid.plotStyle->gridVisible=true;
        FigureAction camera;
        camera.kind=FigureActionKind::SetCamera;
        camera.figure=1;
        camera.subplotIndex=1;
        camera.cameraAzimuth=132;
        camera.cameraElevation=-27;
        figures.apply({grid,camera});
        QTRY_VERIFY_WITH_TIMEOUT(canvas->frameCurrent(),5000);
        const auto rotated=canvas->cachedImage();
        QVERIFY(rotated!=gridOn&&rotated!=gridOff);
        const auto rotatedPath=output.filePath(QStringLiteral("grid-rotated.svg"));
        QVERIFY2(figures.exportFigure(1,rotatedPath,options,&error),qPrintable(error));
        QFile rotatedFile(rotatedPath);
        QVERIFY(rotatedFile.open(QIODevice::ReadOnly));
        const auto rotatedSvg=rotatedFile.readAll();
        QVERIFY(rotatedSvg!=svg);
        QVERIFY(rotatedSvg.contains("#d7dce0"));
        if(!artifacts.isEmpty())
            QVERIFY(rotated.save(QDir(artifacts).filePath(QStringLiteral("axes-grid-3d-rotated.png"))));
    }
}

void RasterPresentationTests::compactPublicationPngPreservesVisiblePixels(){
    QTemporaryDir project;
    QVERIFY(project.isValid());
    MainWindow window(false);
    window.configureAutosave(false);
    QString error;
    QVERIFY2(window.createProjectAt(project.path(),QStringLiteral("Publication gutters"),&error),qPrintable(error));
    auto* document=window.currentDocument();
    QVERIFY(document);
    const QDir output=QFileInfo(document->path()).absoluteDir();
    document->textDocument()->setPlainText(QStringLiteral(R"p(
figure(1);
record style=options(context_visible=0);
subplot(2,2,1); plot([0,1,2,3],[0,2,1,3]); plotstyle(style); title("First curve"); xlabel("Time"); ylabel("Value");
subplot(2,2,2); plot([0,1,2,3],[2,1,3,0]); plotstyle(style); title("Second curve"); xlabel("Time");
subplot(2,2,3); plot([0,1,2,3],[1,3,2,4]); plotstyle(style); title("Third curve"); xlabel("Time"); ylabel("Value");
subplot(2,2,4); plot([0,1,2,3],[3,2,4,1]); plotstyle(style); title("Fourth curve"); xlabel("Time");
exportgraphics("default.png",options(width_cm=24,height_cm=16,dpi=180));
exportgraphics("compact.png",options(width_cm=24,height_cm=16,dpi=180,layout="compact"));
exportgraphics("default-again.png",options(width_cm=24,height_cm=16,dpi=180));
figure(2);
plot([0,1,2,3],[0,2,1,3]); plotstyle(style); xlabel("Time"); ylabel("Value");
legend("Single curve",options(location="northwest"));
exportgraphics("single.png",options(width_cm=15,height_cm=8,dpi=300));
exportgraphics("single-compact.png",options(width_cm=15,height_cm=8,dpi=300,layout="compact"));
)p"));
    window.resize(1000,700);
    window.show();
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),8000);
    QVERIFY2(window.runCurrentDocument(&error),qPrintable(error));
    QTRY_VERIFY_WITH_TIMEOUT(!window.isWorking(),16000);
    QCOMPARE(window.problemCount(),0);

    const QImage standard(output.filePath(QStringLiteral("default.png")));
    const QImage compact(output.filePath(QStringLiteral("compact.png")));
    const QImage standardAgain(output.filePath(QStringLiteral("default-again.png")));
    QVERIFY2(!standard.isNull()&&!compact.isNull()&&!standardAgain.isNull(),qPrintable(window.resultsText()));
    QCOMPARE(standard.size(),QSize(qRound(24*180/2.54),qRound(16*180/2.54)));
    QVERIFY(compact.width()<standard.width());
    QVERIFY(compact.height()<standard.height());
    const int expectedResolution=qRound(180/0.0254);
    QCOMPARE(standard.dotsPerMeterX(),expectedResolution);
    QCOMPARE(standard.dotsPerMeterY(),expectedResolution);
    QCOMPARE(compact.dotsPerMeterX(),expectedResolution);
    QCOMPARE(compact.dotsPerMeterY(),expectedResolution);
    QVERIFY(standardAgain==standard);

    const auto nonwhitePixels=[](const QImage& image){
        const QImage rgb=image.convertToFormat(QImage::Format_RGB32);
        std::vector<QRgb> values;
        for(int y=0;y<rgb.height();++y){
            const auto* row=reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
            for(int x=0;x<rgb.width();++x)
                if(row[x]!=qRgb(255,255,255)) values.push_back(row[x]);
        }
        return values;
    };
    const auto before=nonwhitePixels(standard);
    QVERIFY(before.size()>1000);
    QVERIFY2(nonwhitePixels(compact)==before,"Compact export changed plot or text pixels.");

    const QImage single(output.filePath(QStringLiteral("single.png")));
    const QImage trimmed(output.filePath(QStringLiteral("single-compact.png")));
    QVERIFY(!single.isNull()&&!trimmed.isNull());
    QCOMPARE(single.size(),QSize(qRound(15*300/2.54),qRound(8*300/2.54)));
    QVERIFY(trimmed.width()<single.width());
    QVERIFY(trimmed.height()<single.height());
    QCOMPARE(trimmed.dotsPerMeterX(),single.dotsPerMeterX());
    QCOMPARE(trimmed.dotsPerMeterY(),single.dotsPerMeterY());
    QVERIFY2(nonwhitePixels(trimmed)==nonwhitePixels(single),"Compact single panel changed plot or legend pixels.");

    const auto middleGap=[](const QImage& image, bool measureRows){
        const QImage rgb=image.convertToFormat(QImage::Format_RGB32);
        const int across=measureRows?rgb.width():rgb.height();
        const int along=measureRows?rgb.height():rgb.width();
        int gap=0;
        int longest=0;
        for(int scan=along*35/100;scan<along*65/100;++scan){
            bool white=true;
            for(int pixel=0;pixel<across&&white;++pixel){
                white=rgb.pixel(measureRows?pixel:scan,measureRows?scan:pixel)==qRgb(255,255,255);
            }
            gap=white?gap+1:0;
            longest=std::max(longest,gap);
        }
        return longest;
    };
    const int rowGap=middleGap(compact,true);
    const int columnGap=middleGap(compact,false);
    QVERIFY(rowGap>0);
    QVERIFY(columnGap>0);
    QCOMPARE(standard.height()-compact.height(),middleGap(standard,true)-rowGap);
    QCOMPARE(standard.width()-compact.width(),middleGap(standard,false)-columnGap);
}

void RasterPresentationTests::workbookActionsDoNotChangeHiddenSource(){
    QTemporaryDir temp;QVERIFY(temp.isValid());MainWindow window(false);QString error;
    QVERIFY2(window.createProjectAt(temp.path(),QStringLiteral("MixedDocuments"),&error),qPrintable(error));
    auto* source=window.currentDocument();QVERIFY(source);QFile csv(temp.filePath(QStringLiteral("data.csv")));QVERIFY(csv.open(QIODevice::WriteOnly));csv.write("a,b\n1,2\n");csv.close();
    QVERIFY2(window.openWorkbook(csv.fileName(),&error),qPrintable(error));auto* book=window.currentWorkbook();QVERIFY(book);QTRY_VERIFY_WITH_TIMEOUT(!book->isLoading(),3000);
    QVERIFY(!window.currentDocument());QVERIFY(!window.currentEditor());QVERIFY(book->setCell(1,0,QStringLiteral("42"),&error));QVERIFY(window.saveCurrentDocument(&error));
    QFile reread(csv.fileName());QVERIFY(reread.open(QIODevice::ReadOnly));QVERIFY(reread.readAll().contains("42"));
    auto* workspace=window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"));QVERIFY(workspace);workspace->setCurrentIndex(0);QCOMPARE(window.currentDocument(),source);
    QVERIFY(!source->isModified());
}
int main(int argc,char** argv){if(!penta::test::requireOffscreenTestPlatform(argc,argv))return 77;QApplication app(argc,argv);RasterPresentationTests tests;const int result=QTest::qExec(&tests,argc,argv);shutdownRasterPlotRenderer();return result;}
#include "raster_presentation_tests.moc"
