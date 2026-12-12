#include "../gui/offscreen_test_bootstrap.hpp"
#include "ide/figure_manager.hpp"
#include "ide/raster_plot_canvas.hpp"
#include "plotting/plot_template.hpp"
#include "plotting/native_export.hpp"
#include <QAction>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>

namespace {
penta::runtime::FigureAction curve(double low,double high){penta::runtime::FigureAction a;a.kind=penta::runtime::FigureActionKind::Plot;a.dimensions=2;a.axes={-1,-1,-1};a.algebraId="A_gamma_v1";a.gamma=1;a.curves.push_back({{{low,0,0},{high,1,0}},"source curve"});return a;}
penta::runtime::FigureAction properties(penta::runtime::PlotStylePatch patch){penta::runtime::FigureAction a;a.kind=penta::runtime::FigureActionKind::ConfigurePlot;a.plotStyle=std::move(patch);return a;}
}
class PublicationPlotTests:public QObject {
    Q_OBJECT
private slots:
    void holdPreservesOriginalSamples(){
        penta::FigureManager figures(nullptr,false);const auto first=curve(0,1),second=curve(2,3);figures.apply({first});
        penta::runtime::PlotStylePatch hold;hold.hold=true;figures.apply({properties(hold),second});
        auto state=figures.figureState(1);QVERIFY(state);QCOMPARE(state->curves.size(),std::size_t(2));QVERIFY(state->curves[0].points==first.curves[0].points);QVERIFY(state->curves[1].points==second.curves[0].points);
        hold.hold=false;figures.apply({properties(hold),first});state=figures.figureState(1);QCOMPARE(state->curves.size(),std::size_t(1));QVERIFY(state->curves[0].points==first.curves[0].points);
    }
    void movieSizedBatchShowsOnlyFinalSubplotStates() {
        using namespace penta::runtime;
        penta::FigureManager figures(nullptr, false);
        QSignalSpy errors(&figures, &penta::FigureManager::error);
        FigureAction staticFigure;
        staticFigure.kind = FigureActionKind::Select;
        staticFigure.figure = 7;
        const auto staticPlot = curve(-3, -2);
        FigureAction left;
        left.kind = FigureActionKind::Subplot;
        left.figure = 8;
        left.rows = 1;
        left.columns = 2;
        left.subplotIndex = 1;
        FigureAction right = left;
        right.subplotIndex = 2;
        figures.apply({staticFigure, staticPlot, left, curve(0, 1), right, curve(0, 1)});
        QCOMPARE(errors.count(), 0);

        const auto gridAction = [&](int index) -> QAction* {
            const auto panels = figures.findChildren<QWidget*>(QStringLiteral("subplot%1").arg(index));
            for (auto* panel : panels)
                if (panel->property("figureNumber").toInt() == 8)
                    return panel->findChild<QAction*>(QStringLiteral("plotGrid"));
            return nullptr;
        };
        auto* leftGrid = gridAction(1);
        auto* rightGrid = gridAction(2);
        QVERIFY(leftGrid && rightGrid);
        QVERIFY(leftGrid->isChecked() && rightGrid->isChecked());
        QSignalSpy leftDraws(leftGrid, &QAction::toggled);
        QSignalSpy rightDraws(rightGrid, &QAction::toggled);

        std::vector<FigureAction> batch;
        for (int frame = 1; frame <= 65; ++frame) {
            PlotStylePatch style;
            style.gridVisible = frame % 2 == 0;
            batch.insert(batch.end(), {
                left, curve(frame, frame + 1), properties(style),
                right, curve(-frame - 1, -frame), properties(style)
            });
        }
        figures.apply(batch);
        QCOMPARE(errors.count(), 0);
        // Rebuilding an intermediate scene updates its grid button. Spying
        // here catches needless rebuilds without a machine-dependent timer.
        QCOMPARE(leftDraws.count(), 1);
        QCOMPARE(rightDraws.count(), 1);
        QVERIFY(!leftGrid->isChecked() && !rightGrid->isChecked());
        QCOMPARE(figures.figureCount(), 2);
        const auto saved = figures.figureState(7);
        QVERIFY(saved);
        QCOMPARE(saved->curves.size(), std::size_t(1));
        QCOMPARE(saved->curves.front().points, staticPlot.curves.front().points);
        const auto shown = figures.figureState(8);
        QVERIFY(shown);
        QCOMPARE(shown->activeSubplot, 2);
        QCOMPARE(shown->subplots.size(), std::size_t(2));
        QCOMPARE(shown->subplots[0].curves.size(), std::size_t(1));
        QCOMPARE(shown->subplots[1].curves.size(), std::size_t(1));
        QCOMPARE(shown->subplots[0].curves.front().points.front()[0], 65.0);
        QCOMPARE(shown->subplots[1].curves.front().points.front()[0], -66.0);
    }
    void exportUsesPlotStateAtItsPositionInBatch() {
        using namespace penta::runtime;
        QTemporaryDir output;
        QVERIFY(output.isValid());
        penta::FigureManager figures;
        QSignalSpy errors(&figures, &penta::FigureManager::error);
        const auto firstPath = output.filePath(QStringLiteral("first.png"));
        const auto lastPath = output.filePath(QStringLiteral("last.png"));
        FigureAction firstExport;
        firstExport.kind = FigureActionKind::ExportPlot;
        firstExport.text = firstPath.toUtf8().toStdString();
        FigureExportOptions image;
        image.widthCm = 10;
        image.heightCm = 6;
        image.dpi = 90;
        firstExport.exportOptions = image;
        auto lastExport = firstExport;
        lastExport.text = lastPath.toUtf8().toStdString();
        PlotStylePatch red;
        red.lineWidth = 4;
        red.colors = std::vector<std::array<double, 3>>{{.8, 0, 0}};
        PlotStylePatch blue;
        blue.colors = std::vector<std::array<double, 3>>{{0, 0, .8}};
        figures.apply({curve(0, 1), properties(red), firstExport,
                       curve(2, 3), properties(blue), lastExport});
        QVERIFY2(errors.empty(), errors.empty() ? "" : qPrintable(errors.first().first().toString()));

        const auto colours = [](const QImage& image) {
            std::array<int, 2> counts{};
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) {
                    const auto pixel = image.pixelColor(x, y);
                    if (pixel.red() > 145 && pixel.green() < 90 && pixel.blue() < 90) ++counts[0];
                    if (pixel.blue() > 145 && pixel.green() < 90 && pixel.red() < 90) ++counts[1];
                }
            return counts;
        };
        const QImage first(firstPath), last(lastPath);
        QVERIFY(!first.isNull() && !last.isNull());
        const auto firstColours = colours(first);
        const auto lastColours = colours(last);
        QVERIFY(firstColours[0] > 20 && firstColours[1] == 0);
        QVERIFY(lastColours[1] > 20 && lastColours[0] == 0);
        const auto shown = figures.figureState(1);
        QVERIFY(shown);
        QCOMPARE(shown->curves.size(), std::size_t(1));
        QCOMPARE(shown->curves.front().points.front()[0], 2.0);
    }
    void contextUsesDisplayNameWithCanonicalMetadata(){
        penta::FigureManager figures(nullptr,false);
        figures.showTabs();
        penta::language::AnalysisOptions options;
        options.gamma = .5;
        const auto result = penta::runtime::execute("pentarnion p=i+j; plot([0,1],[0,coeff(p,1)]);", options);
        QVERIFY(result.ok());
        figures.apply(result.figureActions);
        const auto labels=figures.findChildren<QLabel*>();
        QVERIFY(std::ranges::any_of(labels,[](const auto* label) {
            return label->text().contains(QStringLiteral("Coordinates (x, y) | A\u1d67 | \u03b3=0.5"));
        }));
        const auto state=figures.figureState(1);
        QVERIFY(state);
        QCOMPARE(state->gamma,.5);
        QCOMPARE(state->algebraId,QStringLiteral("A_gamma_v1"));

        penta::plotting::NativeFigureScene scene;
        scene.ingest(result.figureActions);
        const auto panels = scene.panels();
        QCOMPARE(panels.size(), std::size_t(1));
        QVERIFY(QString::fromStdString(panels.front().context).contains(QStringLiteral("A\u1d67 | \u03b3=0.5")));
    }
    void projectDefaultDoesNotLabelCliffordOrRealPlots() {
        penta::language::AnalysisOptions options;
        options.gamma = .5;
        const auto result = penta::runtime::execute(
            "algebra C=builtin_algebra(\"clifford\", options(p=3,q=0));"
            "element<C> wave=2*C.e1; figure(3); hold(\"on\");"
            "plot([0,1],[0,coeff(wave,1)]); plot([0,1],[1,2]);", options);
        QVERIFY(result.ok());

        penta::FigureManager figures(nullptr, false);
        figures.showTabs();
        QSignalSpy errors(&figures, &penta::FigureManager::error);
        figures.apply(result.figureActions);
        QCOMPARE(errors.count(), 0);
        const auto state = figures.figureState(3);
        QVERIFY(state);
        QVERIFY(state->algebraId.isEmpty());
        QCOMPARE(state->curves.size(), std::size_t(2));
        const auto labels = figures.findChildren<QLabel*>();
        QVERIFY(std::ranges::any_of(labels, [](const auto* label) {
            return label->text().contains(QStringLiteral("Coordinates (x, y)"));
        }));
        QVERIFY(std::ranges::none_of(labels, [](const auto* label) {
            return label->text().contains(QStringLiteral("\u03b3="));
        }));

        penta::plotting::NativeFigureScene scene;
        scene.ingest(result.figureActions);
        const auto panels = scene.panels(3);
        QCOMPARE(panels.size(), std::size_t(1));
        QCOMPARE(panels.front().context, std::string("Coordinates (x, y)"));
    }
    void styleChangesLeaveDataIntact(){
        penta::FigureManager figures(nullptr,false);const auto plot=curve(-2,4);figures.apply({plot});penta::runtime::PlotStylePatch patch;patch.colors=std::vector<std::array<double,3>>{{{.8,.1,.2}},{{.1,.2,.9}}};patch.lineWidth=3;patch.lineStyle="dashdot";patch.fontSize=16;patch.fontFamily="serif";patch.legendLocation="northwest";patch.legendLabels=std::vector<std::string>{"fitted model"};patch.legendBox=false;patch.equalUnits=true;patch.limitsSet[0]=true;patch.limits[0]=penta::runtime::AxisLimits{-1,2};figures.apply({properties(patch)});
        auto state=figures.figureState(1);QVERIFY(state);QVERIFY(state->curves[0].points==plot.curves[0].points);QCOMPARE(state->style.lineStyle,std::string("dashdot"));QCOMPARE(state->style.fontSize,16.);QVERIFY(state->style.equalUnits);QVERIFY(state->style.limits[0].has_value());QCOMPARE(state->style.limits[0]->upper,2.);QCOMPARE(state->style.legendLabels[0],std::string("fitted model"));
        penta::runtime::PlotStylePatch automatic;automatic.limitsSet={true,true,true};automatic.equalUnits=false;figures.apply({properties(automatic)});QVERIFY(!figures.figureState(1)->style.limits[0]);
    }
    void invalidStyleAndHoldAreTransactional(){
        penta::FigureManager figures(nullptr,false);QSignalSpy errors(&figures,&penta::FigureManager::error);const auto initial=curve(0,1);figures.apply({initial});penta::runtime::PlotStylePatch bad;bad.lineWidth=-1;figures.apply({properties(bad)});QCOMPARE(errors.count(),1);QCOMPARE(figures.figureState(1)->style.lineWidth,2.2);
        penta::runtime::PlotStylePatch hold;hold.hold=true;figures.apply({properties(hold)});auto wrong=initial;wrong.dimensions=3;figures.apply({wrong});QCOMPARE(errors.count(),2);QCOMPARE(figures.figureState(1)->dimensions,2);QCOMPARE(figures.figureState(1)->curves.size(),std::size_t(1));
    }
    void linkTwoDimensionalAxisLimits(){
        using penta::runtime::FigureActionKind;penta::FigureManager figures(nullptr,false);penta::runtime::FigureAction subplot;subplot.kind=FigureActionKind::Subplot;subplot.rows=1;subplot.columns=2;subplot.subplotIndex=1;figures.apply({subplot,curve(0,1)});subplot.subplotIndex=2;figures.apply({subplot,curve(2,4)});penta::runtime::FigureAction link;link.kind=FigureActionKind::LinkAxes;link.linkedPanels={1,2};link.linkedAxesMask=1;figures.apply({link});const auto state=figures.figureState(1);QVERIFY(state);QCOMPARE(state->linkedPanels,std::vector<int>({1,2}));for(const auto& panel:state->subplots){QVERIFY(panel.style.limits[0]);QCOMPARE(panel.style.limits[0]->lower,0.);QCOMPARE(panel.style.limits[0]->upper,4.);QVERIFY(!panel.style.limits[1]);}
        penta::runtime::PlotStylePatch limits;limits.limitsSet[0]=true;limits.limits[0]=penta::runtime::AxisLimits{-.5,.5};figures.apply({properties(limits)});const auto updated=figures.figureState(1);for(const auto& panel:updated->subplots)QCOMPARE(panel.style.limits[0]->upper,.5);
        link.linkedAxesMask=0;link.linkedPanels.clear();figures.apply({link});QVERIFY(figures.figureState(1)->linkedPanels.empty());
    }
    void invalidLinksPreserveExistingState(){
        penta::FigureManager figures(nullptr,false);figures.apply({curve(0,1)});QSignalSpy errors(&figures,&penta::FigureManager::error);penta::runtime::FigureAction link;link.kind=penta::runtime::FigureActionKind::LinkAxes;link.linkedPanels={1,42};link.linkedAxesMask=3;figures.apply({link});QCOMPARE(errors.count(),1);QVERIFY(figures.figureState(1)->linkedPanels.empty());
    }
    void gridToggleIsLocalToItsSubplotAndStoredInTemplates(){
        using namespace penta::runtime;
        penta::FigureManager figures(nullptr,false);
        FigureAction subplot;
        subplot.kind=FigureActionKind::Subplot;
        subplot.rows=1;
        subplot.columns=2;
        subplot.subplotIndex=1;
        figures.apply({subplot,curve(0,1)});
        subplot.subplotIndex=2;
        figures.apply({subplot,curve(2,3)});
        auto* panel=figures.findChild<QWidget*>(QStringLiteral("subplot1"));
        QVERIFY(panel);
        auto* grid=panel->findChild<QAction*>(QStringLiteral("plotGrid"));
        QVERIFY(grid && grid->isChecked());
        grid->trigger();
        auto state=figures.figureState(1);
        QVERIFY(state);
        QVERIFY(!state->subplots.at(0).style.gridVisible);
        QVERIFY(state->subplots.at(1).style.gridVisible);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path=directory.filePath(QStringLiteral("grid.json"));
        QString error;
        QVERIFY2(figures.savePlotTemplate(1,1,path,false,&error),qPrintable(error));
        const auto saved=penta::plotting::readPlotTemplate(std::filesystem::path(path.toStdWString()));
        QVERIFY(!saved.style.gridVisible);

        QFile templateFile(path);
        QVERIFY(templateFile.open(QIODevice::ReadOnly));
        auto legacy=QJsonDocument::fromJson(templateFile.readAll()).object();
        templateFile.close();
        auto legacyStyle=legacy.value(QStringLiteral("style")).toObject();
        legacyStyle.remove(QStringLiteral("grid_visible"));
        legacy.insert(QStringLiteral("style"),legacyStyle);
        QVERIFY(templateFile.open(QIODevice::WriteOnly|QIODevice::Truncate));
        QVERIFY(templateFile.write(QJsonDocument(legacy).toJson())>0);
        templateFile.close();
        QVERIFY(penta::plotting::readPlotTemplate(std::filesystem::path(path.toStdWString())).style.gridVisible);

        PlotStylePatch patch;
        patch.gridVisible=true;
        subplot.subplotIndex=1;
        figures.apply({subplot,properties(patch)});
        QVERIFY(grid->isChecked());
        QVERIFY(figures.figureState(1)->subplots.at(0).style.gridVisible);
    }
    void savedTemplatesRestoreStylesWithoutReplacingData(){
        using namespace penta::runtime;penta::FigureManager figures(nullptr,false);const auto original=curve(0,1);figures.apply({original});PlotStylePatch patch;patch.lineWidth=4;patch.fontFamily="serif";figures.apply({properties(patch)});FigureAction title;title.kind=FigureActionKind::SetTitle;title.text="$p+q$";figures.apply({title});QTemporaryDir directory;QString error;const auto path=directory.filePath("style.json");QVERIFY2(figures.savePlotTemplate(1,0,path,false,&error),qPrintable(error));QVERIFY(!figures.savePlotTemplate(1,0,path,false,&error));auto loaded=std::make_shared<const penta::plotting::PlotTemplate>(penta::plotting::readPlotTemplate(std::filesystem::path(path.toStdWString())));patch.lineWidth=1;figures.apply({properties(patch)});FigureAction apply;apply.kind=FigureActionKind::ApplyPlotTemplate;apply.plotTemplate=loaded;figures.apply({apply});const auto state=figures.figureState(1);QCOMPARE(state->style.lineWidth,4.);QCOMPARE(state->title,QString("$p+q$"));QVERIFY(state->curves[0].points==original.curves[0].points);
    }
    void linkThreeDimensionalCameraModels(){
        using namespace penta::runtime;penta::FigureManager figures(nullptr,false);FigureAction sub;sub.kind=FigureActionKind::Subplot;sub.rows=1;sub.columns=2;auto plot=curve(0,1);plot.dimensions=3;figures.apply({sub,plot});sub.subplotIndex=2;figures.apply({sub,plot});FigureAction link;link.kind=FigureActionKind::LinkCameras;link.linkedPanels={1,2};figures.apply({link});QCOMPARE(figures.figureState(1)->linkedCameras,std::vector<int>({1,2}));QSignalSpy errors(&figures,&penta::FigureManager::error);link.linkedPanels={1,3};figures.apply({link});QCOMPARE(errors.size(),1);QCOMPARE(figures.figureState(1)->linkedCameras,std::vector<int>({1,2}));link.linkedPanels.clear();figures.apply({link});QVERIFY(figures.figureState(1)->linkedCameras.empty());
    }
    void exposedCameraNavigationPropagates(){
        QSKIP("Historical native/GPU visual acceptance is disabled; use the bounded offscreen raster presentation and depth suites.");
    }
    void vectorPdfRequiresActualRenderer(){
        penta::FigureManager figures(nullptr,false);figures.apply({curve(0,1)});QTemporaryDir directory;QVERIFY(directory.isValid());QString error;penta::runtime::FigureExportOptions options;options.widthCm=16;options.heightCm=10;const auto path=directory.filePath("figure.pdf");QVERIFY(!figures.exportFigure(1,path,options,&error));QVERIFY(error.contains("renderer",Qt::CaseInsensitive));QVERIFY(!QFileInfo::exists(path));
    }
    void cleanupTestCase() { penta::shutdownRasterPlotRenderer(); }
};
PENTA_OFFSCREEN_TEST_MAIN(PublicationPlotTests)
#include "publication_plot_tests.moc"
