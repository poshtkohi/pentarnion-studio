#include "model_builder.hpp"
#include "model_settings.hpp"
#include "model_scene.hpp"
#include "execution_coordinator.hpp"
#include "main_window.hpp"
#include "document.hpp"
#include <penta/builder_study.hpp>
#include <QtTest>
#include "offscreen_test_bootstrap.hpp"
#include <QAction>
#include <QTabWidget>
#include <QCheckBox>
#include <QLineEdit>
#include <QTreeWidget>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QLabel>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QSaveFile>
#include <QWheelEvent>
#include <penta/gizmo.hpp>
#include <QToolButton>

using namespace penta;
using namespace penta::ide;
class ModelBuilderTests:public QObject {
    Q_OBJECT
private slots:
    void edit();
    void loadAndSolve();
    void liveGeometry();
    void contextAndCancel();
    void modelFiles();
    void compactTree();
    void gestures();
    void desktop();
};

void ModelBuilderTests::edit() {
    ExecutionCoordinator worker;
    ModelBuilder window(worker,QDir::tempPath());
    auto trigger=[&](QString name){
        auto* item=window.findChild<QAction*>(name);
        QVERIFY2(item,qPrintable(name));
        item->trigger();
    };
    trigger("builder-heated-plate");
    const auto original=window.script();
    QVERIFY(original.contains("350"));
    QVERIFY(!window.readSource("for (n=1:10) { display(n); }"));
    QCOMPARE(window.script(),original);
    auto* input=window.findChild<QLineEdit*>("builderArg0");
    QVERIFY(input);
    input->setText("375");
    auto* apply=window.findChild<QPushButton*>("builderApply");
    QVERIFY(apply);
    apply->click();
    QVERIFY(window.script().contains("375"));
    trigger("builderUndo");
    QCOMPARE(window.script(),original);
    trigger("builderRedo");
    QVERIFY(window.script().contains("375"));
    QVERIFY(window.readSource(window.script().replace("375","360")));
    QVERIFY(window.script().contains("360"));
    trigger("add_scalar");
    QVERIFY(window.script().contains("lengthScale"));
    trigger("builderRemove");
    QVERIFY(!window.script().contains("lengthScale"));
    QVERIFY(window.readSource({}));
    for (auto id:{"cadrectangle","cadmesh","mpmodel","mpcomponent","region","boundary",
                  "material","heat_transfer","fixed","stationary","mpsolve","mpplot"})
        trigger(QStringLiteral("add_")+id);
    const auto generated=mp::builder::parse(window.script().toStdString());
    QCOMPARE(generated.steps.size(),std::size_t(12));
    QCOMPARE(generated.steps.at(1).call,std::string("cadmesh"));
    QVERIFY(!window.property("calculating").toBool());
    QVERIFY(window.findChild<QPlainTextEdit*>("builderSource")->isReadOnly());
}

void ModelBuilderTests::loadAndSolve() {
#ifndef PENTA_TEST_CAD
    QSKIP("Build with CAD for mesh and study tests");
#else
    ExecutionCoordinator worker;
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    ModelBuilder window(worker,temp.path());
    window.resize(1320,780);
    window.show();
    const auto* status=window.findChild<QLabel*>("builderStatus");
    const auto* solve=window.findChild<QAction*>("builderSolve");
    auto* build=window.findChild<QAction*>("builderMesh");
    auto* scene=window.findChild<ModelScene*>("builderScene");
    QVERIFY(status && solve && scene && build);
    auto* mesh=window.findChild<ModelScene*>("builderMeshScene");
    auto* geometry=window.findChild<ModelScene*>("builderGeometry");
    auto* tabs=window.findChild<QTabWidget*>("builderViews");
    QVERIFY(mesh && geometry && tabs);
    const auto items=window.findChildren<QAction*>();
    int models=0;
    for (auto* a:items) {
        const auto id=a->objectName();
        const bool cellular=id.startsWith("ion-") || id.startsWith("membrane-") || id.startsWith("cell-");
        if (!id.startsWith("builder-") && !cellular) continue;
        ++models;
        a->trigger();
        QVERIFY2(!status->property("error").toBool(),qPrintable(id+" "+status->text()));
        QVERIFY2(!mesh->mesh().cells.size(),qPrintable(id));
        const auto script=window.script();
        QVERIFY(script.contains("% Pentarnion Model Builder 1"));
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("previewing").toBool(),15000);
        auto* info=window.findChild<QLabel*>("builderGeometryNote");
        QCOMPARE(tabs->currentIndex(),0);
        QVERIFY2(!geometry->bodies().empty(),qPrintable(id+" "+info->text()));
        QVERIFY(!tabs->isTabEnabled(1) && !tabs->isTabEnabled(2));
        const auto gallery=qEnvironmentVariable("PENTA_BUILDER_SCREENSHOTS");
        if (!gallery.isEmpty()) {
            QCoreApplication::processEvents();
            QVERIFY(window.grab().save(QDir(gallery).filePath(id+"-geometry.png")));
        }
        build->trigger();
        QVERIFY(window.property("calculating").toBool());
        QVERIFY(!window.readSource("real test=0;"));
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
        QVERIFY2(!mesh->mesh().cells.empty(),qPrintable(id+" "+status->text()));
        QVERIFY(!mesh->mesh().tags.empty());
        QVERIFY(mesh->fields().empty());
        QCOMPARE(tabs->currentIndex(),1);
        if (!gallery.isEmpty() && id=="builder-window")
            QVERIFY(window.grab().save(QDir(gallery).filePath(id+"-mesh.png")));
        if(id=="builder-heated-plate") {
            auto* viewport=mesh->findChild<QWidget*>("modelViewport");
            QVERIFY(viewport);
            mesh->setPickMode("region");
            QTest::mouseClick(viewport,Qt::LeftButton,Qt::NoModifier,viewport->rect().center());
            QVERIFY(mesh->selection() && mesh->selection()->tag>0);
            window.findChild<QAction*>("picked_")->trigger();
            QVERIFY(window.script().contains("tags=["));
            QVERIFY(mesh->mesh().cells.empty());
            window.findChild<QAction*>("builderUndo")->trigger();
            QCOMPARE(window.script(),script);
        }
        window.findChild<QAction*>("builderSolve")->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),25000);
        QVERIFY2(!scene->fields().empty(),qPrintable(id+" "+status->text()));
        QCOMPARE(tabs->currentIndex(),2);
        QVERIFY(!mesh->mesh().cells.empty() && mesh->fields().empty());
        tabs->setCurrentIndex(1);
        QVERIFY(!scene->fields().empty());
        tabs->setCurrentIndex(2);
        QCOMPARE(script,window.script());
        const auto screenshots=qEnvironmentVariable("PENTA_BUILDER_SCREENSHOTS");
        if (!screenshots.isEmpty()) {
            QCoreApplication::processEvents();
            QVERIFY(window.grab().save(QDir(screenshots).filePath(id+".png")));
        }
        window.findChild<QAction*>("builderChecks")->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),25000);
        QVERIFY2(!scene->fields().empty(),qPrintable(id+" "+status->text()));
        if (id=="builder-heated-plate") {
            QVERIFY(std::abs(scene->summary().mean-325)<1e-6);
            const auto image=temp.filePath("heat.png"),report=temp.filePath("heat.html");
            QVERIFY(window.exportResult(image,"png"));
            QCOMPARE(QImage(image).size(),QSize(2400,1600));
            QVERIFY(window.exportResult(report,"report"));
            QFile f(report);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const auto result=f.readAll();
            QVERIFY(result.contains("Mean 325") && result.contains("data:image/png;base64,"));
            QVERIFY(!window.exportResult(report,"animation"));
            QCOMPARE(QFileInfo(report).size(),result.size());
        } else if (id=="builder-pulse") {
            QCOMPARE(scene->frameCount(),21);
            QCOMPARE(scene->fields().size(),std::size_t(2));
            QVERIFY(!scene->fields().front().vectors.empty());
        } else if (id=="builder-transient-heat") {
            QCOMPARE(scene->frameCount(),5);
            scene->setFrame(4);
            const auto path=temp.filePath("movie.html");
            QVERIFY(window.exportResult(path,"animation"));
            QCOMPARE(scene->frame(),4);
            QFile frames(path);
            QVERIFY(frames.open(QIODevice::ReadOnly));
            QCOMPARE(frames.readAll().count("<section"),5);
        } else if (id=="builder-joule-heating") {
            QCOMPARE(scene->fields().size(),std::size_t(2));
            window.findChild<QAction*>("builderCompare")->trigger();
            auto* second=window.findChild<ModelScene*>("builderSecondScene");
            QVERIFY(second && second->isVisible() && second->fieldIndex()!=scene->fieldIndex());
        } else if (cellular) {
            const auto& outputs=scene->fields();
            const auto frames=outputs.front().times.size();
            for (const auto& f:outputs) {
                QCOMPARE(f.times.size(),frames);
                QCOMPARE(f.values.back().size(),scene->mesh().points.size());
            }
            if (id.startsWith("cell-")) {
                QCOMPARE(frames,std::size_t(11));
                QCOMPARE(scene->mesh().dimension,3);
            } else if (id.startsWith("membrane-")) {
                QVERIFY(frames>=2);
                QVERIFY(std::any_of(outputs.begin(),outputs.end(),[](const auto& f){
                    return f.name=="voltage" && f.unit=="mV";
                }));
            } else if (id=="ion-double-layer") QCOMPARE(frames,std::size_t(41));
            else QCOMPARE(frames,std::size_t(1));
            if (id=="cell-osmotic-swelling")
                QVERIFY(std::any_of(outputs.begin(),outputs.end(),[](const auto& f){
                    return f.displacement && !f.vectors.empty();
                }));
        } else if (id=="builder-solid-beam") {
            QVERIFY(scene->fields().front().displacement);
        }
        // Exercise every template through the real document store, including
        // transient vector fields and high-order results on a second mesh.
        const auto fields=scene->fields();
        const auto cells=scene->mesh().cells;
        const auto path=temp.filePath(id+".pmp");
        QVERIFY2(window.saveModel(path),qPrintable(id+" "+status->text()));
        if (!gallery.isEmpty() && (cellular || id=="builder-move" || id=="builder-rotate" || id=="builder-scale")){
            QFile from(path);
            QSaveFile out(QDir(gallery).filePath(id+".pmp"));
            QVERIFY(from.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly));
            QCOMPARE(out.write(from.readAll()),from.size());
            QVERIFY(out.commit());
        }
        QVERIFY2(window.openModel(path),qPrintable(id+" "+status->text()));
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("previewing").toBool(),15000);
        QCOMPARE(window.script(),script);
        QVERIFY(scene->mesh().cells==cells);
        QCOMPARE(scene->fields().size(),fields.size());
        for(std::size_t i=0;i<fields.size();++i){
            const auto& restored=scene->fields()[i];
            QVERIFY(restored.times==fields[i].times && restored.values==fields[i].values &&
                    restored.vectors==fields[i].vectors && restored.displacement==fields[i].displacement);
        }
    }
    QCOMPARE(models,30);

    // The source may sit below the project root where relative CAD files live.
    QVERIFY(QDir(temp.path()).mkpath("project/sub"));
    runtime::ExecutionOptions settings;
    settings.dataDirectory=QDir(temp.filePath("project")).filesystemPath();
    const auto writePart=runtime::execute(R"(record part=cadbox(0,0,0,1,1,1); cadwrite(part,"block.step");)",{},settings);
    QVERIFY(writePart.ok());
    SourceSnapshot imported;
    imported.path=temp.filePath("project/sub/model.p");
    imported.projectPath=temp.filePath("project/project.pprj");
    imported.source=R"(record shape=cadread("block.step"); record grid=cadmesh(shape,0.29);)";
    QVERIFY(window.readDocument(imported));
    build->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
    QVERIFY2(!mesh->mesh().cells.empty(),qPrintable(status->text()));
    QCOMPARE(mesh->mesh().dimension,3);
    auto stored=temp.filePath("project/cad model.pmp");
    QVERIFY(window.saveModel(stored,false));
    QVERIFY(window.openModel(stored));
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("previewing").toBool(),15000);
    QVERIFY(!window.property("previewError").toBool());
    build->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
    QVERIFY2(!mesh->mesh().cells.empty(),qPrintable(status->text()));
    // A failed downstream reference check must not prevent a new experiment.
    window.findChild<QAction*>("builder-heated-plate")->trigger();
    QVERIFY(window.readSource(window.script().replace("350","380")+"\nassert(1==0);\n"));
    window.findChild<QAction*>("builderSolve")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
    QVERIFY(std::abs(scene->summary().mean-340)<1e-6);
    window.findChild<QAction*>("builderChecks")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
    QVERIFY(status->property("error").toBool());
    QVERIFY(scene->fields().empty());
    build->trigger();
    window.findChild<QPushButton*>("builderCancel")->click();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),15000);
    QVERIFY(scene->mesh().cells.empty());
#endif
}

void ModelBuilderTests::liveGeometry() {
#ifndef PENTA_TEST_CAD
    QSKIP("Build with CAD for interactive geometry tests");
#else
    ExecutionCoordinator worker;
    QTemporaryDir temp;
    ModelBuilder window(worker,temp.path());
    window.resize(1320,780);
    window.show();
    auto* tabs=window.findChild<QTabWidget*>("builderViews");
    auto* geo=window.findChild<ModelScene*>("builderGeometry");
    auto* mesh=window.findChild<ModelScene*>("builderMeshScene");
    auto* results=window.findChild<ModelScene*>("builderScene");
    auto* details=window.findChild<QLabel*>("builderGeometryNote");
    auto* tree=window.findChild<QTreeWidget*>("modelTree");
    auto* through=window.findChild<QCheckBox*>("builderThrough");
    QVERIFY(tabs && geo && mesh && results && details && tree && through);
    QCOMPARE(tabs->tabText(0),"Geometry");
    QCOMPARE(tabs->tabText(1),"Mesh");
    QCOMPARE(tabs->tabText(2),"Results");
    auto ready=[&](){return !window.property("previewing").toBool();};
    auto maxRadius=[&]{
        double radius=0;
        for(const auto& b:geo->bodies()) for(auto p:b.points) radius=std::max(radius,std::hypot(p[0],p[1],p[2]));
        return radius;
    };
    window.findChild<QAction*>("builder-sphere")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY2(std::abs(maxRadius()-1)<1e-7,qPrintable(details->text()));
    const auto [low,high]=geo->bounds();
    for (int axis=0;axis<3;++axis) QVERIFY(std::abs(high[axis]-low[axis]-2)<1e-6);
    const auto initial=window.script();
    QVERIFY(window.exportResult(temp.filePath("sphere.png"),"png"));
    QVERIFY(!window.exportResult(temp.filePath("report.html"),"report"));
    auto* value=window.findChild<QLineEdit*>("builderArg0");
    QVERIFY(value);
    value->setText("-1");
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY(window.property("previewError").toBool());
    QVERIFY(!window.exportResult(temp.filePath("stale.png"),"png"));
    value->setText("0.4");
    value->setText("0.75");
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY2(std::abs(maxRadius()-.75)<1e-7,qPrintable(details->text()));
    QCOMPARE(window.script(),initial);
    QVERIFY(mesh->mesh().cells.empty() && results->fields().empty());
    window.findChild<QPushButton*>("builderRevert")->click();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY(std::abs(maxRadius()-1)<1e-7);
    auto* port=geo->findChild<QWidget*>("modelViewport");
    QVERIFY(port);
    QTest::mouseClick(port,Qt::LeftButton,Qt::NoModifier,port->rect().center());
    QCOMPARE(tree->currentItem()->data(0,Qt::UserRole).toInt(),1);
    // No source actions, even for a program that cannot complete a solve.
    QVERIFY(window.readSource("record a=cadbox(0,0,0,1,1,1); record b=cadbox(2,0,0,1,1,1); assert(0==1);"));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QCOMPARE(geo->bodies().size(),std::size_t(2));
    auto* objects=geo->findChild<QComboBox*>("modelSceneBody");
    QVERIFY(objects);
    objects->setCurrentIndex(2);
    QCOMPARE(tree->currentItem()->data(0,Qt::UserRole).toInt(),1);
    window.findChild<QAction*>("builder-window")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QCOMPARE(geo->bodies().size(),std::size_t(1));
    QVERIFY(geo->bodies()[0].name=="frame");
    auto items=tree->findItems("cutter",Qt::MatchContains|Qt::MatchRecursive);
    QVERIFY(!items.isEmpty());
    tree->setCurrentItem(items.front());
    through->setChecked(true);
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QCOMPARE(geo->bodies().size(),std::size_t(2));
    through->setChecked(false);
    // Change the document before the previous worker result can arrive.
    QTest::qWait(10);
    window.findChild<QAction*>("builder-assembly")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QCOMPARE(geo->bodies().size(),std::size_t(2));
    QStringList materials;
    for (const auto& b:geo->bodies()) materials.push_back(QString::fromStdString(b.material));
    QVERIFY2(materials.contains("ceramic") && materials.contains("glass"),qPrintable(materials.join(" ")));
    window.findChild<QAction*>("builderSolve")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),20000);
    QCOMPARE(tabs->currentIndex(),2);
    QVERIFY(!mesh->mesh().cells.empty() && !results->fields().empty());
    QCOMPARE(geo->bodies().size(),std::size_t(2));
    auto* conductivity=window.findChild<QLineEdit*>("builderArg0");
    QVERIFY(conductivity);
    conductivity->setText("2");
    QVERIFY(!tabs->isTabEnabled(2));
    window.findChild<QPushButton*>("builderApply")->click();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY(mesh->mesh().cells.empty() && results->fields().empty());
    QVERIFY(!window.property("previewError").toBool());
    QVERIFY(window.readSource(""));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QVERIFY(geo->bodies().empty());
#endif
}

void ModelBuilderTests::contextAndCancel(){
    QTemporaryDir temp;
    ExecutionCoordinator worker;
    ModelBuilder window(worker,temp.path());
    window.resize(1320,780);
    window.show();
    auto* tree=window.findChild<QTreeWidget*>("modelTree");
    auto* menu=window.findChild<QMenu*>("builderItemMenu");
    auto* erase=window.findChild<QAction*>("builderDelete");
    auto* undo=window.findChild<QAction*>("builderUndo");
    auto* redo=window.findChild<QAction*>("builderRedo");
    auto* geo=window.findChild<ModelScene*>("builderGeometry");
    QVERIFY(tree && menu && erase && undo && redo && geo);
    const QString source="record first=cadbox(0,0,0,1,1,1); record second=cadsphere(2,0,0,0.3);";
    QVERIFY(window.readSource(source));
    auto ready=[&]{return !window.property("previewing").toBool();};
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    const auto original=window.script();
    auto context=[&](QTreeWidgetItem* row) {
        tree->scrollToItem(row);
        const auto pos=tree->visualItemRect(row).center();
        QContextMenuEvent ev(QContextMenuEvent::Mouse,pos,tree->viewport()->mapToGlobal(pos));
        QCoreApplication::sendEvent(tree->viewport(),&ev);
    };
    context(tree->topLevelItem(0));
    QVERIFY(!menu->isVisible());
    const auto items=tree->findItems("second",Qt::MatchContains|Qt::MatchRecursive);
    QVERIFY(!items.isEmpty());
    context(items.first());
    QTRY_VERIFY(menu->isVisible());
    QVERIFY(menu->actions().contains(erase));
    QTest::mouseClick(menu,Qt::LeftButton,Qt::NoModifier,menu->actionGeometry(erase).center());
    QTRY_VERIFY(!menu->isVisible());
    QVERIFY(!window.script().contains("second") && window.script().contains("first"));
    undo->trigger();
    QCOMPARE(window.script(),original);
    redo->trigger();
    QVERIFY(!window.script().contains("second"));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
#ifdef PENTA_TEST_CAD
    auto* port=geo->findChild<QWidget*>("modelViewport");
    auto* move=window.findChild<QToolButton*>("modelMove");
    QVERIFY(port && move);
    const auto centre=port->rect().center();
    const auto single=window.script();
    QTest::mouseClick(port,Qt::RightButton,Qt::NoModifier,centre);
    QTRY_VERIFY(menu->isVisible());
    QTest::mouseClick(menu,Qt::LeftButton,Qt::NoModifier,menu->actionGeometry(erase).center());
    QTRY_VERIFY(!menu->isVisible());
    QVERIFY(!window.script().contains("first"));
    undo->trigger();
    QCOMPARE(window.script(),single);
    QTRY_VERIFY_WITH_TIMEOUT(ready(),10000);
    QTest::mouseClick(move,Qt::LeftButton);
    QTest::mousePress(port,Qt::LeftButton,Qt::NoModifier,centre);
    const auto to=centre+QPoint(44,15);
    QMouseEvent drag(QEvent::MouseMove,to,port->mapToGlobal(to),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
    QCoreApplication::sendEvent(port,&drag);
    QTest::keyClick(port,Qt::Key_Escape);
    QTest::mouseRelease(port,Qt::LeftButton,Qt::NoModifier,to);
    QVERIFY(window.isVisible());
    QCOMPARE(window.script(),single);
    QVERIFY(redo->isEnabled());
    QTest::mousePress(port,Qt::RightButton,Qt::NoModifier,centre);
    QMouseEvent pan(QEvent::MouseMove,to,port->mapToGlobal(to),Qt::NoButton,Qt::RightButton,Qt::NoModifier);
    QCoreApplication::sendEvent(port,&pan);
    QTest::mouseRelease(port,Qt::RightButton,Qt::NoModifier,to);
    QVERIFY(!menu->isVisible());
    QCOMPARE(window.script(),single);
    const auto file=temp.filePath("saved project.pmp");
    QVERIFY(window.saveModel(file));
    MainWindow studio(false,nullptr,false);
    QVERIFY(studio.findChild<QAction*>("modelOpen"));
    QTimer::singleShot(0,&studio,[&]{
        auto* dialog=studio.findChild<ModelBuilder*>("modelBuilderDialog");
        if(dialog)dialog->reject();
        QVERIFY(dialog);
        QCOMPARE(dialog->script(),single);
        QCOMPARE(dialog->modelPath(),file);
    });
    QString problem;
    QVERIFY2(studio.openSourcePath(file,&problem),qPrintable(problem));
#endif
}

void ModelBuilderTests::modelFiles() {
#ifndef PENTA_TEST_CAD
    QSKIP("Build with CAD for model file round trips");
#else
    ExecutionCoordinator worker;
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    int executions=0;
    ModelBuilder window(worker,temp.path());
    window.resize(1320,780);
    window.show();
    auto action=[&](const char* id){return window.findChild<QAction*>(QString::fromLatin1(id));};
    for(const char* id:{"builderOpen","builderSave","builderSaveAs","builderRevertSaved",
                        "builderIncludeResults","builder-window","builderSolve","builderUndo","builderRedo"})
        QVERIFY2(action(id),id);
    auto* overview=window.findChild<ModelScene*>("builderGeometry");
    auto* mesh=window.findChild<ModelScene*>("builderMeshScene");
    auto* results=window.findChild<ModelScene*>("builderScene");
    auto* tabs=window.findChild<QTabWidget*>("builderViews");
    auto* status=window.findChild<QLabel*>("builderStatus");
    QVERIFY(overview && mesh && results && tabs && status);
    auto ready=[&]{return !window.property("previewing").toBool() && !window.property("calculating").toBool();};
    // The CAD worker can update the preview. Opening or reverting a model must
    // never schedule a script run, even when it contains a valid solve node.
    connect(&worker,&ExecutionCoordinator::finished,&window,[&](const WorkResult& work){
        for(const auto& file:work.files) if(file.execution) ++executions;
    });
    action("builder-window")->trigger();
    QVERIFY(window.modelPath().isEmpty());
    QVERIFY(window.readSource(window.script()+"\nassert(0==1);\n"));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
    const QString original=window.script();
    action("builderSolve")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(ready(),25000);
    QVERIFY2(!results->fields().empty(),qPrintable(status->text()));
    QVERIFY(!mesh->mesh().cells.empty());
    QCOMPARE(executions,1);
    const auto grid=mesh->mesh();
    const auto field=results->fields().front();
    const double mean=results->summary().mean;
    QVERIFY(std::abs(mean-0.5)<1e-6);
    const QString full=temp.filePath("window solved.pmp"),compact=temp.filePath("window compact.pmp");
    const QString source=temp.filePath("window.p"),broken=temp.filePath("broken.pmp");
    QVERIFY2(window.saveModel(full,true),qPrintable(status->text()));
    QCOMPARE(QFileInfo(window.modelPath()),QFileInfo(full));
    QVERIFY2(window.saveModel(compact,false),qPrintable(status->text()));
    QCOMPARE(QFileInfo(window.modelPath()),QFileInfo(compact));
    QVERIFY(QFileInfo(full).size()>QFileInfo(compact).size() && QFileInfo(compact).size()>0);

    QVERIFY(window.openModel(compact));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
    QCOMPARE(window.script(),original);
    QVERIFY(!overview->bodies().empty());
    QVERIFY(mesh->mesh().cells.empty() && results->fields().empty());
    QVERIFY(!tabs->isTabEnabled(1) && !tabs->isTabEnabled(2));
    QCOMPARE(executions,1);

    auto checkRestored=[&]{
        QCOMPARE(QFileInfo(window.modelPath()),QFileInfo(full));
        QCOMPARE(window.script(),original);
        QVERIFY(tabs->isTabEnabled(1) && tabs->isTabEnabled(2));
        QVERIFY(mesh->mesh().points==grid.points && mesh->mesh().cells==grid.cells);
        QVERIFY(mesh->mesh().tags==grid.tags && mesh->mesh().regions==grid.regions);
        QVERIFY(!results->fields().empty());
        const auto& restored=results->fields().front();
        QVERIFY(restored.name==field.name && restored.unit==field.unit);
        QVERIFY(restored.times==field.times && restored.values==field.values);
        QVERIFY(std::abs(results->summary().mean-mean)<1e-12);
        QCOMPARE(executions,1);
    };
    QVERIFY2(window.openModel(full),qPrintable(status->text()));
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
    checkRestored();
    tabs->setCurrentIndex(2);
    auto* history=window.findChild<QCheckBox*>("builderShowHistory");
    QVERIFY(history);
    history->click();
    checkRestored();
    history->click();
    checkRestored();
    QCOMPARE(tabs->currentIndex(),2);
    QVERIFY(!window.isWindowModified());
    auto* input=window.findChild<QLineEdit*>("builderArg0");
    auto* apply=window.findChild<QPushButton*>("builderApply");
    QVERIFY(input && apply);
    input->setText("1.5");
    apply->click();
    QVERIFY(window.script()!=original);
    QVERIFY(action("builderUndo")->isEnabled());
    QVERIFY(results->fields().empty());
    QVERIFY(window.revertModel());
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
    checkRestored();
    QVERIFY(!action("builderUndo")->isEnabled() && !action("builderRedo")->isEnabled());

    // Extension, content integrity and external edit checks are independent.
    QVERIFY(window.saveModel(full,true));
    QVERIFY(!window.saveModel(source,true));
    QVERIFY(!QFileInfo::exists(source));
    QVERIFY(QFile::copy(full,source));
    QVERIFY(!window.openModel(source));
    QFile corrupt(broken);
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    QVERIFY(corrupt.write("Not a model")>0);
    corrupt.close();
    QVERIFY(!window.openModel(broken));
    checkRestored();
    QFile external(full);
    QVERIFY(external.open(QIODevice::WriteOnly|QIODevice::Append));
    const QByteArray marker="edited outside Studio";
    QCOMPARE(external.write(marker),qint64(marker.size()));
    external.close();
    QVERIFY(!window.saveModel(full,true));
    QVERIFY(external.open(QIODevice::ReadOnly));
    QVERIFY(external.readAll().endsWith(marker));
    checkRestored();
#endif
}

void ModelBuilderTests::compactTree() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    ExecutionCoordinator worker;
    ModelBuilder window(worker,temp.path());
    window.resize(1320,780);
    window.show();
    auto* tree=window.findChild<QTreeWidget*>("modelTree");
    auto* raw=window.findChild<QCheckBox*>("builderShowHistory");
    auto* apply=window.findChild<QPushButton*>("builderApply");
    auto* revert=window.findChild<QPushButton*>("builderRevert");
    auto* undo=window.findChild<QAction*>("builderUndo");
    auto* redo=window.findChild<QAction*>("builderRedo");
    auto* remove=window.findChild<QAction*>("builderRemove");
    QVERIFY(tree && raw && apply && revert && undo && redo && remove);
    QVERIFY(!raw->isChecked());
    auto section=[&]{return tree->findItems("Geometry",Qt::MatchExactly|Qt::MatchRecursive).value(0);};
    auto first=[&]{return section()->child(0);};
    auto input=[&](const char* id){return window.findChild<QLineEdit*>(id);};
    auto select=[&](int child){
        first()->setExpanded(true);
        tree->setCurrentItem(first()->child(child));
    };
    // Existing documents contain three off-origin scales and one rotation.
    const QString legacy=R"(
record torus_source=cadtorus(2,0,0,1,0.25);
record torus_centred=cadtranslate(torus_source,-2,0,0);
record torus_scaled=cadscale(torus_centred,1.25);
record torus_source2=cadtranslate(torus_scaled,2,0,0);
record torus_centred2=cadtranslate(torus_source2,-2,0,0);
record torus_scaled2=cadscale(torus_centred2,0.8);
record torus_source3=cadtranslate(torus_scaled2,2,0,0);
record torus_centred3=cadtranslate(torus_source3,-2,0,0);
record torus_scaled3=cadscale(torus_centred3,1.5);
record torus_source4=cadtranslate(torus_scaled3,2,0,0);
record torus=cadrotate(torus_source4,2,0,0,1,0,0,1.5707963267948966);
)";
    QVERIFY(window.readSource(legacy));
    const auto initial=window.script();
    QVERIFY(section());
    QCOMPARE(section()->childCount(),1);
    QCOMPARE(first()->text(0),QStringLiteral("Torus · torus"));
    QCOMPARE(first()->childCount(),4);
    QVERIFY(!first()->isExpanded());
    QCOMPARE(first()->child(0)->text(0),"Dimensions");
    QCOMPARE(first()->child(1)->text(0),"Position");
    QCOMPARE(first()->child(2)->text(0),"Rotation");
    QCOMPARE(first()->child(3)->text(0),"Scale");
    select(2);
    QVERIFY(input("builderAxisX") && input("builderAngle"));
    QCOMPARE(input("builderAxisX")->text().toDouble(),1.);
    QCOMPARE(input("builderAngle")->text().toDouble(),90.);
    auto ready=[&]{return !window.property("previewing").toBool();};
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
#ifdef PENTA_TEST_CAD
    auto* geo=window.findChild<ModelScene*>("builderGeometry");
    QVERIFY2(!window.property("previewError").toBool(),qPrintable(window.findChild<QLabel*>("builderGeometryNote")->text()));
    QCOMPARE(geo->bodies().size(),std::size_t(1));
    QCOMPARE(geo->bodies().front().name,std::string("torus"));
    const auto gallery=qEnvironmentVariable("PENTA_BUILDER_SCREENSHOTS");
    if (!gallery.isEmpty()) {
        QVERIFY(window.grab().save(QDir(gallery).filePath("torus-tree.png")));
        QVERIFY(window.saveModel(QDir(gallery).filePath("torus.pmp"),false));
    }
#endif
    raw->click();
    QCOMPARE(section()->childCount(),11);
    QVERIFY(first()->text(0).contains("torus_source"));
    QCOMPARE(tree->currentItem(),section()->child(10));
    QVERIFY(input("builderArg7"));
    QVERIFY(std::abs(input("builderArg7")->text().toDouble()-std::acos(-1.)/2)<1e-12);
#ifdef PENTA_TEST_CAD
    if (!gallery.isEmpty()) QVERIFY(window.grab().save(QDir(gallery).filePath("torus-history.png")));
#endif
    raw->click();
    QCOMPARE(window.script(),initial);
    QCOMPARE(tree->currentItem(),first()->child(2));
    QVERIFY(!undo->isEnabled() && !window.isWindowModified());
    select(3);
    QVERIFY(input("builderScale"));
    QCOMPARE(input("builderScale")->text().toDouble(),1.5);
    input("builderScale")->setText("-1");
    raw->click();
    QVERIFY(!raw->isChecked() && window.isWindowModified());
    apply->click();
    QVERIFY(!window.findChild<QLabel*>("builderSettingsError")->text().isEmpty());
    QCOMPARE(window.script(),initial);
    revert->click();
    QVERIFY(!window.isWindowModified());
    input("builderScale")->setText("2");
#ifdef PENTA_TEST_CAD
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
    const auto [previewLow,previewHigh]=geo->bounds();
    QVERIFY(std::abs(previewHigh[0]-previewLow[0]-5)<.03);
    QCOMPARE(window.script(),initial);
#endif
    apply->click();
    const auto scaled=window.script();
    QVERIFY(scaled!=initial);
    QCOMPARE(section()->childCount(),1);
    QCOMPARE(tree->currentItem(),first()->child(3));
    QVERIFY(std::abs(input("builderScale")->text().toDouble()-2)<1e-12);
    undo->trigger();
    QCOMPARE(window.script(),initial);
    raw->click();
    raw->click();
    QVERIFY(redo->isEnabled());
    redo->trigger();
    QCOMPARE(window.script(),scaled);

    select(0);
    QVERIFY(input("builderArg3"));
    input("builderArg3")->setText("1.2");
    apply->click();
    QVERIFY(window.script().contains("torus_source = cadtorus(2, 0, 0, 1.2, 0.25)"));
    select(1);
    QVERIFY(input("builderPositionX"));
    QCOMPARE(input("builderPositionX")->text().toDouble(),2.);
    input("builderPositionX")->setText("3");
    input("builderPositionZ")->setText("4");
    apply->click();
    const auto moved=window.script();
    select(2);
    input("builderAngle")->setText("0");
    apply->click();
    const auto placed=window.script();
    QVERIFY(placed!=moved);
    QCOMPARE(section()->childCount(),1);
    QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
#ifdef PENTA_TEST_CAD
    QVERIFY2(!window.property("previewError").toBool(),qPrintable(window.findChild<QLabel*>("builderGeometryNote")->text()));
    const auto [low,high]=geo->bounds();
    QVERIFY(std::abs((low[0]+high[0])/2-3)<.02);
    QVERIFY(std::abs((low[2]+high[2])/2-4)<.02);
    QVERIFY(std::abs(high[0]-low[0]-5.8)<.03);
    QVERIFY(std::abs(high[2]-low[2]-1)<.03);
#endif
    const auto file=temp.filePath("ring.pmp");
    QVERIFY(window.saveModel(file,false));
    QVERIFY(window.openModel(file));
    QCOMPARE(window.script(),placed);
    QCOMPARE(section()->childCount(),1);
    select(1);
    QCOMPARE(input("builderPositionZ")->text().toDouble(),4.);
    select(3);
    QVERIFY(std::abs(input("builderScale")->text().toDouble()-2)<1e-12);
    QVERIFY(!remove->isEnabled());
    tree->setCurrentItem(first());
    remove->trigger();
    QCOMPARE(section()->childCount(),0);
    QVERIFY(!window.script().contains("torus"));
    undo->trigger();
    QCOMPARE(window.script(),placed);
    raw->click();
    const int rows=section()->childCount();
    remove->trigger();
    QCOMPARE(section()->childCount(),rows-1);
    undo->trigger();
    QCOMPARE(window.script(),placed);
    raw->click();

    // A Boolean added after a transformed body must not pick a private alias.
    QVERIFY(window.readSource("record shell=cadsphere(0,0,0,3);\n"+legacy));
    QCOMPARE(section()->childCount(),2);
    window.findChild<QAction*>("add_caddifference")->trigger();
    QVERIFY(window.script().contains("caddifference(shell, torus)"));
    undo->trigger();
    tree->setCurrentItem(section()->child(1));
    const auto pair=window.script();
    window.findChild<QAction*>("builderUp")->trigger();
    QVERIFY(first()->text(0).contains("Torus"));
    window.findChild<QAction*>("builderDown")->trigger();
    QCOMPARE(window.script(),pair);

    // A hand-authored branch consumes an intermediate solid.
    QVERIFY(window.readSource("record a_source=cadbox(0,0,0,1,1,1); record a=cadscale(a_source,2); "
                              "record b=cadtranslate(a_source,3,0,0);"));
    QCOMPARE(section()->childCount(),3);
    QVERIFY(window.readSource("record disk=caddisk(0,0,1);"));
    select(1);
    QVERIFY(input("builderPositionY") && !input("builderPositionZ"));
    select(2);
    QVERIFY(!input("builderAxisX") && input("builderAngle"));
    input("builderAngle")->setText("-30");
    apply->click();
    QCOMPARE(section()->childCount(),1);
    QVERIFY(std::abs(input("builderAngle")->text().toDouble()+30)<1e-10);
}

void ModelBuilderTests::gestures() {
#ifndef PENTA_TEST_CAD
    QSKIP("Build with CAD for geometry gestures");
#else
    namespace g=mp::gizmo;
    struct Exercise {
        const char *project,*body,*tool;
        g::Mode mode;
        g::Handle handle;
        int snap;
        const char* capture;
    };
    const Exercise exercises[]{
        {"builder-move","sample","modelMove",g::Mode::Move,g::Handle::X,1,"gizmo-move"},
        {"builder-move","sample","modelMove",g::Mode::Move,g::Handle::X,2,"gizmo-vertex"},
        {"builder-rotate","strip","modelRotate",g::Mode::Rotate,g::Handle::Z,1,"gizmo-rotate"},
        {"builder-scale","pad","modelScale",g::Mode::Scale,g::Handle::X,1,"gizmo-scale"}
    };
    const auto gallery=qEnvironmentVariable("PENTA_BUILDER_SCREENSHOTS");
    auto point=[](g::Pixel p){return QPoint(qRound(p[0]),qRound(p[1]));};
    auto pixel=[](QPoint p){return g::Pixel{double(p.x()),double(p.y())};};
    for(const auto& ex:exercises) {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        ExecutionCoordinator worker;
        ModelBuilder window(worker,temp.path());
        window.resize(1320,780);
        window.show();
        auto* geo=window.findChild<ModelScene*>("builderGeometry");
        auto* results=window.findChild<ModelScene*>("builderScene");
        auto* load=window.findChild<QAction*>(ex.project);
        auto* checks=window.findChild<QAction*>("builderChecks");
        auto* undo=window.findChild<QAction*>("builderUndo");
        auto* redo=window.findChild<QAction*>("builderRedo");
        auto* status=window.findChild<QLabel*>("builderStatus");
        QVERIFY(geo && results && load && checks && undo && redo && status);
        auto* viewport=geo->findChild<QWidget*>("modelViewport");
        auto* bodies=geo->findChild<QComboBox*>("modelSceneBody");
        auto* tool=geo->findChild<QToolButton*>(ex.tool);
        auto* snap=geo->findChild<QComboBox*>("modelSnap");
        auto* grid=geo->findChild<QDoubleSpinBox*>("modelGrid");
        QVERIFY(viewport && bodies && tool && snap && grid);
        auto ready=[&]{return !window.property("previewing").toBool();};
        load->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
        const int index=bodies->findData(QString::fromLatin1(ex.body));
        QVERIFY2(index>0,ex.body);
        bodies->setCurrentIndex(index);
        QTest::mouseClick(tool,Qt::LeftButton);
        snap->setCurrentIndex(ex.snap);
        if(ex.mode==g::Mode::Move && ex.snap==1)grid->setValue(.25);
        QCoreApplication::processEvents();
        QVERIFY(tool->isChecked());
        QCOMPARE(snap->currentIndex(),ex.snap);
        // Leave room for the transformed solid in the frozen camera.
        const auto centre=viewport->rect().center();
        QWheelEvent wheel(centre,viewport->mapToGlobal(centre),QPoint(),QPoint(0,-360),
                          Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(viewport,&wheel);
        const auto frame=geo->gizmoFrame();
        QVERIFY(frame);
        const auto& f=*frame;
        QPoint press,release;
        bool found=false;
        for(const auto& path:g::paths(f,ex.mode)) {
            if(path.handle!=ex.handle)continue;
            if(ex.mode==g::Mode::Rotate) {
                // Start away from a projected ring intersection. Advance one
                // quarter of the closed polyline to turn the strip by 90 degrees.
                const auto n=path.points.size()-1;
                for(std::size_t j=0;j<n;++j) {
                    press=point(path.points[j]);
                    if(g::pick(f,ex.mode,pixel(press))!=ex.handle)continue;
                    release=point(path.points[(j+n/4)%n]);
                    found=true;
                    break;
                }
            } else {
                press=point(path.points.back());
                if(ex.mode==g::Mode::Scale) {
                    release=point({f.screen[0]+1.5*(press.x()-f.screen[0]),
                                   f.screen[1]+1.5*(press.y()-f.screen[1])});
                } else if(ex.snap==2) {
                    // Snap only X to a corner of the separate reference post.
                    release=point(g::project(f,{1,1,1.25}));
                } else {
                    release=press+point({2*f.scale*f.right[0],-2*f.scale*f.up[0]});
                }
                found=g::pick(f,ex.mode,pixel(press))==ex.handle;
            }
            break;
        }
        QVERIFY2(found,ex.capture);
        QVERIFY(viewport->rect().contains(press) && viewport->rect().contains(release));
        const auto before=window.script();
        QTest::mousePress(viewport,Qt::LeftButton,Qt::NoModifier,press);
        // Deliver an explicit held-button move, also on the offscreen platform.
        QMouseEvent move(QEvent::MouseMove,release,viewport->mapToGlobal(release),
                         Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(viewport,&move);
        QCOMPARE(window.script(),before);
        const bool captured=gallery.isEmpty() ||
            window.grab().save(QDir(gallery).filePath(QString::fromLatin1(ex.capture)+".png"));
        QTest::mouseRelease(viewport,Qt::LeftButton,Qt::NoModifier,release);
        QVERIFY(captured);
        QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
        const auto after=window.script();
        QVERIFY2(before!=after,qPrintable(status->text()));
        QVERIFY(!window.property("previewError").toBool());
        auto* tree=window.findChild<QTreeWidget*>("modelTree");
        QVERIFY(tree && tree->currentItem());
        QCOMPARE(tree->currentItem()->childCount(),4);
        QVERIFY(tree->currentItem()->text(0).contains(ex.body));
        QVERIFY(tree->findItems("_source",Qt::MatchContains|Qt::MatchRecursive).isEmpty());
        // The whole gesture is one edit, even for a composite CAD operation.
        undo->trigger();
        QCOMPARE(window.script(),before);
        QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
        redo->trigger();
        QCOMPARE(window.script(),after);
        QTRY_VERIFY_WITH_TIMEOUT(ready(),15000);
        QVERIFY(!window.property("previewError").toBool());
        checks->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(!window.property("calculating").toBool(),25000);
        QVERIFY2(!results->fields().empty(),qPrintable(status->text()));
        const auto s=results->summary();
        if(ex.mode==g::Mode::Move) {
            QVERIFY(std::abs(s.mean-310)<1e-6);
            QVERIFY(std::abs(s.maximum-s.minimum-10)<1e-6);
        } else if(ex.mode==g::Mode::Rotate) {
            QVERIFY(std::abs(s.maximum-s.minimum-5)<1e-6);
            QVERIFY(std::abs(s.measure-1.8)<1e-6);
        } else {
            // The script also compares the integrated electrode current to
            // conductivity times area divided by thickness at the imposed 1 V.
            QVERIFY(std::abs(s.measure-1.5*1.5*.75)<1e-6);
            QVERIFY(std::abs(s.mean-.5)<1e-6);
        }
    }
#endif
}

void ModelBuilderTests::desktop() {
    MainWindow studio(false,nullptr,false);
    auto* action=studio.findChild<QAction*>("modelBuilder");
    auto* from=studio.findChild<QAction*>("modelFromEditor");
    QVERIFY(action && from);
    auto choose=[&studio]{
        auto* window=studio.findChild<ModelBuilder*>("modelBuilderDialog");
        QVERIFY(window);
        window->findChild<QAction*>("builder-heated-plate")->trigger();
        window->findChild<QPushButton*>("builderSend")->click();
    };
    QTimer::singleShot(0,&studio,choose);
    action->trigger();
    auto* first=studio.currentDocument();
    QVERIFY(first && first->isModified());
    const auto source=first->text();
    first->textDocument()->setPlainText(QString(source).replace("350","370"));
    QTimer::singleShot(0,&studio,[&studio]{
        auto* window=studio.findChild<ModelBuilder*>("modelBuilderDialog");
        if (window)window->findChild<QPushButton*>("builderSend")->click();
    });
    from->trigger();
    QVERIFY(studio.currentDocument()!=first);
    QCOMPARE(studio.currentDocument()->text(),first->text());
    QVERIFY(first->text().contains("370"));
}

PENTA_OFFSCREEN_TEST_MAIN(ModelBuilderTests)
#include "model_builder_tests.moc"
