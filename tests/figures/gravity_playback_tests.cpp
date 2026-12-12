#include "../gui/offscreen_test_bootstrap.hpp"
#include "../native_document_cache_test.hpp"
#include "ide/execution_coordinator.hpp"
#include "ide/figure_manager.hpp"
#include "ide/main_window.hpp"
#include "plotting/movie_recording.hpp"
#include "runtime/interactive_toolbox.hpp"

#include <QAction>
#include <QColor>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <array>
#include <cmath>

namespace {
using Point = std::array<double,3>;
using Clip = penta::plotting::MovieClip;

std::shared_ptr<Clip> shownClip(const penta::runtime::ExecutionResult& result) {
    for (const auto& action : result.figureActions) {
        if (action.kind==penta::runtime::FigureActionKind::ShowMovie) return action.movie;
    }
    return {};
}

QDialog* visiblePlayer(const penta::FigureManager& manager) {
    for (auto* dialog : manager.findChildren<QDialog*>(QStringLiteral("recordedFigurePlayer"))) {
        if (dialog->isVisible()) return dialog;
    }
    return nullptr;
}

bool closePoint(const Point& left,const Point& right) {
    return std::hypot(left[0]-right[0],left[1]-right[1],left[2]-right[2])<1e-9;
}

Point sampleAt(const std::vector<Point>& samples,double modelTime) {
    const double index=modelTime*(samples.size()-1)/500.0;
    const auto lower=static_cast<std::size_t>(std::floor(index));
    const auto upper=std::min(lower+1,samples.size()-1);
    return {std::lerp(samples[lower][0],samples[upper][0],index-lower),
            std::lerp(samples[lower][1],samples[upper][1],index-lower),
            std::lerp(samples[lower][2],samples[upper][2],index-lower)};
}

int nearbyColorPixels(const QImage& image,const Point& color) {
    const auto rgb=image.convertToFormat(QImage::Format_RGB32);
    const auto expected=QColor::fromRgbF(color[0],color[1],color[2]);
    int matched=0;
    for (int y=0;y<rgb.height();++y) {
        const auto* row=reinterpret_cast<const QRgb*>(rgb.constScanLine(y));
        for (int x=0;x<rgb.width();++x) {
            const auto pixel=row[x];
            if (std::abs(qRed(pixel)-expected.red())<22 &&
                std::abs(qGreen(pixel)-expected.green())<22 &&
                std::abs(qBlue(pixel)-expected.blue())<22) ++matched;
        }
    }
    return matched;
}
}

class GravityPlaybackTests final : public QObject {
    Q_OBJECT
    QTemporaryDir project_;
private slots:
    void initTestCase() {
        if (!penta::interactiveToolboxAvailable()) QSKIP("Interactive Controls and Animation is unavailable.");
        // Share one fresh project between the two scripts so the test catches
        // cross-document bundling as well as independent callback DLLs.
        const QDir examples(QStringLiteral(PENTA_SOURCE_DIR "/examples/published-studies/PentarnionGravity500"));
        QVERIFY(project_.isValid());
        for (const auto* name : {"project.pprj","TwoBody.p","ThreeBody.p"}) {
            const auto file=QString::fromLatin1(name);
            QVERIFY2(QFile::copy(examples.filePath(file),project_.filePath(file)),name);
        }
    }

    void runAndReplay_data() {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("figure");
        QTest::addColumn<int>("bodies");
        QTest::newRow("two bodies") << QStringLiteral("TwoBody.p") << 22 << 2;
        QTest::newRow("three bodies") << QStringLiteral("ThreeBody.p") << 32 << 3;
    }

    void runAndReplay() {
        QFETCH(QString,file);
        QFETCH(int,figure);
        QFETCH(int,bodies);
        QLocale::setDefault(QLocale::c());

        const auto nativeCache=std::filesystem::path(project_.filePath(QStringLiteral(".penta-cache")).toStdU16String());
        const auto before=penta::test::nativeDocumentCache(nativeCache);
        std::shared_ptr<Clip> full, replay;
        std::size_t compilerAttempts=0;
        bool runFinished=false, runOk=false, replayFinished=false, replayOk=false;
        bool replayHadNoSolveOutput=false;
        penta::MainWindow window(false);
        window.resize(1280,810);
        window.show();
        QString error;
        QVERIFY2(window.openProjectPath(project_.filePath(QStringLiteral("project.pprj")),&error,false),qPrintable(error));
        QVERIFY2(window.openSourcePath(project_.filePath(file),&error),qPrintable(error));
        auto* worker=window.findChild<penta::ExecutionCoordinator*>();
        QVERIFY(worker);
        auto* manager=window.figureManager();
        QSignalSpy errors(manager,&penta::FigureManager::error);
        connect(worker,&penta::ExecutionCoordinator::finished,&window,[&](const penta::WorkResult& work) {
            if (work.kind!=penta::WorkKind::RunFile) return;
            runFinished=true;
            if (work.files.empty() || !work.files.front().execution) return;
            const auto& result=*work.files.front().execution;
            runOk=result.ok();
            compilerAttempts=result.nativeCompilation.compilerAttempts;
            full=shownClip(result);
        });
        connect(worker,&penta::ExecutionCoordinator::interactiveFinished,&window,[&](const penta::InteractiveWorkResult& work) {
            if (!work.file.execution || !(replay=shownClip(*work.file.execution))) return;
            replayFinished=true;
            replayOk=work.file.execution->ok();
            replayHadNoSolveOutput=work.file.execution->output.empty() &&
                work.file.execution->nativeCompilation.compilerAttempts==0;
        });
        auto* run=window.findChild<QAction*>(QStringLiteral("runFile"));
        QVERIFY(run && run->isEnabled());
        QCOMPARE(run->shortcut(),QKeySequence(Qt::Key_F5));
        run->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(runFinished && !window.isWorking(),90000);
        QVERIFY2(runOk && full,qPrintable(window.resultsText()));
        const auto compiled=penta::test::nativeDocumentCache(nativeCache);
        QCOMPARE(compiled.libraries.size(),before.libraries.size()+1);
        QCOMPARE(compiled.objects.size(),before.objects.size()+2);
        QVERIFY(compiled.standaloneLibraries.empty());
        for (const auto& [path, library] : before.libraries) {
            const auto stillActive=compiled.libraries.find(path);
            QVERIFY(stillActive!=compiled.libraries.end() && stillActive->second==library);
        }
        for (const auto& [path, library] : compiled.libraries)
            if (!before.libraries.contains(path)) QCOMPARE(library.members.size(),std::size_t(2));
        QCOMPARE(errors.count(),0);
        QCOMPARE(full->figure,figure);
        const auto console=window.resultsText();
        QVERIFY(console.contains(QStringLiteral("Final simulation time 500")));
        QVERIFY(console.contains(QStringLiteral("Newtonian control: final time and maximum absolute energy drift 500")));
        QCOMPARE(full->status().frames,std::size_t(6000));
        QCOMPARE(full->status().durationSeconds,500.0);
        QCOMPARE(full->status().fps,12.0);
        QVERIFY(full->status().generated);
        QVERIFY(full->status().retainedBytes<8*1024*1024);

        auto* dialog=visiblePlayer(*manager);
        QVERIFY(dialog);
        auto* timeline=dialog->findChild<QSlider*>(QStringLiteral("recordedFigureFrame"));
        auto* canvas=dialog->findChild<QLabel*>(QStringLiteral("recordedFigureCanvas"));
        auto* playback=dialog->findChild<QPushButton*>(QStringLiteral("recordedFigurePlayback"));
        auto* time=dialog->findChild<QLabel*>(QStringLiteral("recordedFigureTime"));
        QVERIFY(timeline && canvas && playback && time);
        QCOMPARE(timeline->minimum(),1);
        QCOMPARE(timeline->maximum(),6000);
        if (full->status().playing) playback->click();
        QVERIFY(!full->status().playing);
        timeline->setValue(200);
        playback->click();
        QTRY_VERIFY_WITH_TIMEOUT(timeline->value()>201,6000);
        playback->click();
        QVERIFY(!full->status().playing);

        const auto figureState=manager->figureState(figure);
        QVERIFY(figureState);
        const auto count=static_cast<std::size_t>(bodies);
        QCOMPARE(figureState->curves.size(),count);
        for (const auto& body:figureState->curves) QCOMPARE(body.points.size(),std::size_t(5001));

        const auto beforeMid=canvas->pixmap().toImage();
        timeline->setValue(3001);
        QCOMPARE(full->status().position,std::size_t(3001));
        QVERIFY(time->text().contains(QStringLiteral("250.00 / 500.00")));
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->pixmap().isNull() && canvas->pixmap().toImage()!=beforeMid,6000);
        const auto midpointImage=canvas->pixmap().toImage();
        const auto middle=full->frame(3001);
        QVERIFY(middle && middle->panels.size()==1);
        const auto& panel=middle->panels.front();
        QCOMPARE(panel.particleMarkers.size(),count);
        QCOMPARE(panel.curves.size(),3*count);
        QCOMPARE(panel.curveWidths.size(),panel.curves.size());
        const double modelTime=500.0*3000/5999;
        for (std::size_t body=0;body<count;++body) {
            const auto& samples=figureState->curves[body].points;
            const auto& marker=panel.particleMarkers[body];
            QVERIFY(closePoint(marker.position,sampleAt(samples,modelTime)));
            const auto trail=2*count+body;
            QVERIFY(closePoint(panel.curves[trail].points.front(),sampleAt(samples,modelTime-8.5)));
            QVERIFY(closePoint(panel.curves[trail].points.back(),marker.position));
            QVERIFY(panel.curveWidths[trail]>panel.curveWidths[count+body]);
            QVERIFY(panel.style.colors[trail]==marker.color);
            QVERIFY2(nearbyColorPixels(midpointImage,marker.color)>12,"A particle colour is missing from the rendered midpoint.");
            for (std::size_t earlier=0;earlier<body;++earlier) {
                QVERIFY(!closePoint(marker.position,panel.particleMarkers[earlier].position));
                QVERIFY(marker.color!=panel.particleMarkers[earlier].color);
            }
        }

        timeline->setValue(6000);
        QCOMPARE(full->status().position,std::size_t(6000));
        QVERIFY(time->text().contains(QStringLiteral("499.92 / 500.00")));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=midpointImage,6000);
        const auto lastImage=canvas->pixmap().toImage();
        const auto last=full->frame(6000);
        timeline->setValue(1);
        QCOMPARE(full->status().position,std::size_t(1));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=lastImage,6000);
        const auto first=full->frame(1);
        QVERIFY(first && last);
        QCOMPARE(first->panels.front().curves.size(),count); // References only at first model time.
        for (std::size_t body=0;body<count;++body) {
            const auto& saved=figureState->curves[body].points;
            QVERIFY(closePoint(first->panels.front().particleMarkers[body].position,saved.front()));
            QVERIFY(closePoint(last->panels.front().particleMarkers[body].position,saved.back()));
        }

        const auto artifactDir=qEnvironmentVariable("PENTA_MOVIE_QA_DIR");
        if (!artifactDir.isEmpty()) {
            QVERIFY(QDir().mkpath(artifactDir));
            QVERIFY(midpointImage.save(QDir(artifactDir).filePath(file+QStringLiteral("-midpoint.png"))));
        }

        auto* controls=manager->interactiveFigureHost(figure);
        QVERIFY(controls);
        auto* seconds=controls->findChild<QSlider*>(QStringLiteral("interactiveSlider"));
        auto* apply=controls->findChild<QPushButton*>(QStringLiteral("interactiveButton"));
        QVERIFY(seconds && apply && apply->isEnabled());
        QCOMPARE(seconds->value(),499); // The slider's zero position represents one second.
        seconds->setValue(49);
        apply->click();
        QTRY_VERIFY_WITH_TIMEOUT(replayFinished,10000);
        QVERIFY2(replayOk && replay && replayHadNoSolveOutput,qPrintable(window.resultsText()));
        QCOMPARE(window.resultsText().count(QStringLiteral("Final simulation time")),1);
        QCOMPARE(window.resultsText().count(QStringLiteral("Newtonian control: final time")),1);
        QCOMPARE(replay->status().frames,std::size_t(600));
        QCOMPARE(replay->status().durationSeconds,50.0);
        auto* shorter=visiblePlayer(*manager);
        QVERIFY(shorter);
        auto* shorterTimeline=shorter->findChild<QSlider*>(QStringLiteral("recordedFigureFrame"));
        QVERIFY(shorterTimeline);
        QCOMPARE(shorterTimeline->maximum(),600);
        const auto replayFirst=replay->frame(1);
        const auto replayLast=replay->frame(600);
        QVERIFY(replayFirst && replayLast);
        for (std::size_t body=0;body<count;++body) {
            QVERIFY(closePoint(replayFirst->panels.front().particleMarkers[body].position,first->panels.front().particleMarkers[body].position));
            QVERIFY(closePoint(replayLast->panels.front().particleMarkers[body].position,last->panels.front().particleMarkers[body].position));
        }
        QCOMPARE(errors.count(),0);

        runFinished=false;
        QVERIFY(run->isEnabled());
        run->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(runFinished && !window.isWorking(),90000);
        QVERIFY2(runOk && full,qPrintable(window.resultsText()));
        QCOMPARE(compilerAttempts,std::size_t(0));
        const auto reused=penta::test::nativeDocumentCache(nativeCache);
        QVERIFY(reused.libraries==compiled.libraries && reused.objects==compiled.objects);
    }
};

PENTA_OFFSCREEN_TEST_MAIN(GravityPlaybackTests)
#include "gravity_playback_tests.moc"
