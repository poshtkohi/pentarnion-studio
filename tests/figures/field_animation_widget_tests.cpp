#include "../gui/offscreen_test_bootstrap.hpp"
#include "ide/figure_manager.hpp"
#include "plotting/field_animation.hpp"
#include "plotting/movie_recording.hpp"
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QtTest>
#include <algorithm>

namespace {
std::shared_ptr<const penta::plotting::FieldAnimationData> frames(bool loop=false){auto data=std::make_shared<penta::plotting::FieldAnimationData>();data->nx=3;data->x={0,.5,1};data->t={0,.1,.2};data->components=5;data->fps=60;data->loop=loop;data->selectedFrames={0,1,2};for(int t=0;t<3;++t)for(int x=0;x<3;++x)for(int c=0;c<5;++c)data->values.push_back(100*c+10*t+x);penta::plotting::validateFieldAnimation(*data);return data;}
penta::runtime::FigureAction animation(bool loop=false){penta::runtime::FigureAction a;a.kind=penta::runtime::FigureActionKind::SetAnimation;a.algebraId="A_gamma_v1";a.gamma=1;a.animation=frames(loop);return a;}
}
class FieldAnimationWidgetTests:public QObject {
    Q_OBJECT
private slots:
    void recordingPreviewScrubsWithoutChangingSource(){
        penta::runtime::InterpreterSession session;
        penta::runtime::ExecutionOptions settings;
        settings.uiGuiHost=true;
        const auto result=session.runFile(R"p(
            figure(1);
            plot([0,1],[1,0]);
            record clip=moviecreate(1,options(fps=5,max_frames=3));
            moviecapture(clip);
            plot([0,1],[2,1]);
            moviecapture(clip);
            plot([0,1],[5,4]);
            moviecapture(clip);
            movieplay(clip);
            moviepause(clip);
        )p",{},settings);
        if(!result.ok()&&!result.runtimeDiagnostics.empty()
            &&result.runtimeDiagnostics.front().message.find("interactive_controls_animation")!=std::string::npos)
            QSKIP("Optional recording module is disabled for this build.");
        QVERIFY2(result.ok(),result.runtimeDiagnostics.empty()?"static error":result.runtimeDiagnostics.front().message.c_str());
        penta::FigureManager manager(nullptr,false);
        QSignalSpy errors(&manager,&penta::FigureManager::error);
        manager.apply(result.figureActions);
        QCOMPARE(errors.count(),0);
        auto* preview=manager.findChild<QDialog*>("recordedFigurePlayer");
        QVERIFY(preview);
        auto* slider=preview->findChild<QSlider*>("recordedFigureFrame");
        QVERIFY(slider);
        QCOMPARE(slider->minimum(),1);
        QCOMPARE(slider->maximum(),3);
        const auto labels=preview->findChildren<QLabel*>();
        const auto frameLabel=std::find_if(labels.begin(),labels.end(),[](const QLabel* label){
            return label->accessibleName()==QStringLiteral("Recorded figure frame");
        });
        QVERIFY(frameLabel!=labels.end());
        const auto* canvas=*frameLabel;
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->pixmap().isNull(),5000);
        const auto qa=qEnvironmentVariable("PENTA_MOVIE_QA_DIR");
        if(!qa.isEmpty()){
            QVERIFY(QDir().mkpath(qa));
            QVERIFY(preview->grab().save(QDir(qa).filePath("movie-player.png")));
        }
        preview->resize(520,410);
        QCoreApplication::processEvents();
        const auto fitted=canvas->pixmap().size();
        QVERIFY(std::abs(fitted.width()*9-fitted.height()*16)<=16);
        const auto* time=preview->findChild<QLabel*>("recordedFigureTime");
        QVERIFY(time&&time->text().contains(QLatin1Char('/')));
        const auto firstFrame=canvas->pixmap().toImage();
        QTest::keyClick(slider,Qt::Key_Right);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=firstFrame,5000);
        const auto movie=std::find_if(result.figureActions.begin(),result.figureActions.end(),
            [](const auto& action){return action.kind==penta::runtime::FigureActionKind::ShowMovie;});
        QVERIFY(movie!=result.figureActions.end()&&movie->movie);
        QCOMPARE(movie->movie->status().position,std::size_t(2));
        QVERIFY(!movie->movie->status().playing);
        QCOMPARE(manager.figureState(1)->curves[0].points[0][1],5.);
        auto* exporter=preview->findChild<QPushButton*>("recordedFigureExportAction");
        QVERIFY(exporter&&exporter->isEnabled());
        QTemporaryDir target;
        QVERIFY(target.isValid());
        const bool mp4Available=penta::plotting::movieMp4Available();
        const auto destination=target.filePath(mp4Available?QStringLiteral("plot movie.mp4"):QStringLiteral("plot movie.avi"));
        bool formVerified=false,imageSaved=qa.isEmpty();
        bool fileSelected=false,fileNameStable=false,chooserAccepted=false,timedOut=false;
        QElapsedTimer elapsed;
        elapsed.start();
        QTimer responder;
        responder.setInterval(10);
        connect(&responder,&QTimer::timeout,preview,[&]{
            auto* modal=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!modal) return;
            if (elapsed.elapsed()>5000) {
                timedOut=true;
                modal->reject();
                return;
            }
            if (auto* chooser=qobject_cast<QFileDialog*>(modal)) {
                const auto name=QFileInfo(destination).fileName();
                if (!fileSelected) {
                    fileSelected=true;
                    chooser->setDirectory(target.path());
                    chooser->selectFile(name);
                    return;
                }
                if (chooser->selectedFiles()!=QStringList{destination}) {
                    fileNameStable=false;
                    chooser->selectFile(name);
                    return;
                }
                if (!fileNameStable) {
                    fileNameStable=true;
                    return;
                }
                chooserAccepted=QMetaObject::invokeMethod(chooser,"accept",Qt::DirectConnection);
                if (!chooserAccepted) chooser->reject();
                return;
            }
            if (modal->objectName()!=QLatin1String("recordedFigureExport")) return;
            auto* format=modal->findChild<QComboBox*>("recordedFigureFormat");
            auto* confirm=modal->findChild<QPushButton*>("recordedFigureSave");
            const auto dimensions=modal->findChildren<QSpinBox*>();
            if (!format||!confirm||dimensions.size()!=2) {
                modal->reject();
                return;
            }
            const int mp4=format->findData(QStringLiteral("mp4"));
            const int avi=format->findData(QStringLiteral("avi"));
            formVerified=modal->width()>=468&&confirm->isDefault()
                &&confirm->text()==QLatin1String("Export")&&avi>=0
                &&format->findData(QStringLiteral("png"))>=0&&(mp4>=0)==mp4Available;
            if (mp4>=0) {
                format->setCurrentIndex(mp4);
                dimensions.front()->setValue(961);
                const bool rejectsOdd=!confirm->isEnabled();
                dimensions.front()->setValue(960);
                formVerified=formVerified&&rejectsOdd&&confirm->isEnabled();
            } else {
                format->setCurrentIndex(avi);
            }
            if (!qa.isEmpty()) imageSaved=modal->grab().save(QDir(qa).filePath("movie-export.png"));
            if (!formVerified) {
                modal->reject();
                return;
            }
            dimensions.front()->setValue(320);
            dimensions.back()->setValue(180);
            confirm->click();
        });
        responder.start();
        exporter->click();
        responder.stop();
        QVERIFY(formVerified);
        QVERIFY(imageSaved);
        QVERIFY2(!timedOut,"Movie export file selection timed out.");
        QVERIFY(chooserAccepted);
        QTRY_VERIFY_WITH_TIMEOUT(exporter->isEnabled(),10000);
        const auto* status=preview->findChild<QLabel*>("recordedFigureStatus");
        QVERIFY(status);
        QVERIFY2(status->text().startsWith(QStringLiteral("Saved 3 frames")),qPrintable(status->text()));
        QFile exported(destination);
        QVERIFY(exported.open(QIODevice::ReadOnly));
        const auto header=exported.read(12);
        QCOMPARE(header.size(),12);
        if (mp4Available) QCOMPARE(header.mid(4,4),QByteArray("ftyp"));
        else {
            QCOMPARE(header.first(4),QByteArray("RIFF"));
            QCOMPARE(header.mid(8,4),QByteArray("AVI "));
        }
        const auto later=session.submit("movieclose(clip);",{},settings);
        QVERIFY(later.ok());
        manager.apply(later.figureActions);
        QTRY_VERIFY_WITH_TIMEOUT(!manager.findChild<QDialog*>("recordedFigurePlayer"),1000);
    }
    void trajectoryPlayerScrubsLongMovieAndReusesSavedSamples(){
        penta::runtime::InterpreterSession session;
        penta::runtime::ExecutionOptions settings;
        settings.uiGuiHost=true;
        const auto result=session.runFile(R"p(
            figure(32);
            matrix timestamps=[0;15;100;500];
            matrix positions=[0,0,0,0,3,0;1,1,0.5,1,3.5,0;4,0,1,4,4.5,1;10,1,1,10,5,1];
            matrix reference=positions;
            plot3(positions(:,1),positions(:,2),positions(:,3));
            hold("on");
            plot3(positions(:,4),positions(:,5),positions(:,6));
            hold("off");
            axis([-1,11,-2,6,-2,3]);
            plotstyle(options(legend_visible=0));
            record clip=moviecreate(32,options(times=timestamps,tracks=positions,reference_tracks=reference,
                fps=12,duration_seconds=500,trail_time=20));
            movieplay(clip);
            moviepause(clip);
        )p",{},settings);
        if(!result.ok()&&!result.runtimeDiagnostics.empty()&&
           result.runtimeDiagnostics.front().message.find("interactive_controls_animation")!=std::string::npos)
            QSKIP("Optional recording module is disabled for this build.");
        QVERIFY2(result.ok(),result.runtimeDiagnostics.empty()?"static error":result.runtimeDiagnostics.front().message.c_str());

        const auto shownMovie=[](const auto& execution){
            const auto entry=std::ranges::find_if(execution.figureActions,[](const auto& action){
                return action.kind==penta::runtime::FigureActionKind::ShowMovie;
            });
            return entry==execution.figureActions.end()?std::shared_ptr<penta::plotting::MovieClip>{}:entry->movie;
        };
        const auto longMovie=shownMovie(result);
        QVERIFY(longMovie);
        penta::FigureManager manager(nullptr,false);
        QSignalSpy errors(&manager,&penta::FigureManager::error);
        manager.apply(result.figureActions);
        QCOMPARE(errors.count(),0);
        auto* viewer=manager.findChild<QDialog*>("recordedFigurePlayer");
        QVERIFY(viewer);
        auto* slider=viewer->findChild<QSlider*>("recordedFigureFrame");
        auto* button=viewer->findChild<QPushButton*>("recordedFigurePlayback");
        auto* counter=viewer->findChild<QLabel*>("recordedFigureCount");
        auto* time=viewer->findChild<QLabel*>("recordedFigureTime");
        auto* canvas=viewer->findChild<QLabel*>("recordedFigureCanvas");
        QVERIFY(slider&&button&&counter&&time&&canvas);
        QCOMPARE(slider->minimum(),1);
        QCOMPARE(slider->maximum(),6000);
        QCOMPARE(counter->text(),QStringLiteral("Frame 1 of 6000"));
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->pixmap().isNull(),6000);
        const auto firstFrame=canvas->pixmap().toImage();

        slider->setValue(201);
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=firstFrame,6000);
        button->click();
        QTRY_VERIFY_WITH_TIMEOUT(longMovie->status().position>201,6000);
        button->click();
        QVERIFY(!longMovie->status().playing);
        const auto pausedAt=longMovie->status().position;
        QTest::qWait(160);
        QCOMPARE(longMovie->status().position,pausedAt);
        button->click();
        QTRY_VERIFY_WITH_TIMEOUT(longMovie->status().position>pausedAt,6000);
        button->click();
        QVERIFY(!longMovie->status().playing);

        slider->setValue(3001);
        QCOMPARE(longMovie->status().position,std::size_t(3001));
        QCOMPARE(counter->text(),QStringLiteral("Frame 3001 of 6000"));
        const auto timeDisplay=[](double position,double duration){
            return QStringLiteral("%L1 / %L2 s").arg(position,0,'f',2).arg(duration,0,'f',2);
        };
        QCOMPARE(time->text(),timeDisplay(250.,500.));
        const auto previous=canvas->pixmap().toImage();
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=previous,6000);
        const auto midpoint=canvas->pixmap().toImage();
        slider->setValue(6000);
        QCOMPARE(longMovie->status().position,std::size_t(6000));
        QCOMPARE(time->text(),timeDisplay(5999./12.,500.));
        QTRY_VERIFY_WITH_TIMEOUT(canvas->pixmap().toImage()!=midpoint,6000);
        const auto lastFrame=canvas->pixmap().toImage();
        QVERIFY(lastFrame!=firstFrame);
        slider->setValue(3001);
        slider->setValue(1);
        QCOMPARE(longMovie->status().position,std::size_t(1));
        QTRY_COMPARE_WITH_TIMEOUT(canvas->pixmap().toImage(),firstFrame,6000);

        const auto shorter=session.submit(R"p(
            record faster=moviecreate(32,options(times=timestamps,tracks=positions,reference_tracks=reference,
                fps=12,duration_seconds=50,trail_time=20));
            movieplay(faster);
            moviepause(faster);
        )p",{},settings);
        QVERIFY2(shorter.ok(),shorter.runtimeDiagnostics.empty()?"static error":shorter.runtimeDiagnostics.front().message.c_str());
        const auto shortMovie=shownMovie(shorter);
        QVERIFY(shortMovie && longMovie->sameSource(*shortMovie));
        manager.apply(shorter.figureActions);
        QCOMPARE(errors.count(),0);
        QCOMPARE(manager.findChildren<QDialog*>("recordedFigurePlayer").size(),1);
        QCOMPARE(manager.findChild<QDialog*>("recordedFigurePlayer"),viewer);
        QCOMPARE(slider->maximum(),600);
        QCOMPARE(time->text(),timeDisplay(0.,50.));
        QTRY_COMPARE_WITH_TIMEOUT(canvas->pixmap().toImage(),firstFrame,6000);
        slider->setValue(600);
        QCOMPARE(shortMovie->status().position,std::size_t(600));
        QCOMPARE(time->text(),timeDisplay(599./12.,50.));
        QTRY_COMPARE_WITH_TIMEOUT(canvas->pixmap().toImage(),lastFrame,6000);
    }
    void sliderAndCoefficientInspectImmutableSamples(){
        penta::FigureManager manager(nullptr,false);const auto action=animation();const auto original=action.animation->values;manager.apply({action});auto state=manager.figureState(1);QVERIFY(state&&state->animation);QCOMPARE(state->curves[0].points[1][1],1.);auto* slider=manager.findChild<QSlider*>("fieldAnimationFrameSlider");QVERIFY(slider);slider->setValue(1);state=manager.figureState(1);QCOMPARE(state->animationFrame,std::size_t(1));QCOMPARE(state->curves[0].points[1][1],11.);
        auto* component=manager.findChild<QComboBox*>("fieldAnimationCoefficient");QVERIFY(component);QCOMPARE(component->count(),5);component->setCurrentIndex(4);state=manager.figureState(1);QCOMPARE(state->animationCoefficient,std::size_t(4));QCOMPARE(state->curves[0].points[1][1],411.);QVERIFY(state->animation->values==original);QVERIFY(state->style.colorLimits==action.animation->coefficientRanges[4]);
    }
    void wideAlgebraFieldsExposeEveryCoefficient(){
        auto data=std::make_shared<penta::plotting::FieldAnimationData>();data->nx=2;data->x={0,1};data->t={0,1};data->components=16;data->algebraId="sedenion_coordinates";data->selectedFrames={0,1};for(int t=0;t<2;++t)for(int node=0;node<2;++node)for(int c=0;c<16;++c)data->values.push_back(100*c+10*t+node);penta::plotting::validateFieldAnimation(*data);penta::runtime::FigureAction action;action.kind=penta::runtime::FigureActionKind::SetAnimation;action.animation=data;penta::FigureManager manager(nullptr,false);manager.apply({action});auto* component=manager.findChild<QComboBox*>("fieldAnimationCoefficient");QVERIFY(component);QCOMPARE(component->count(),16);component->setCurrentIndex(15);auto* slider=manager.findChild<QSlider*>("fieldAnimationFrameSlider");slider->setValue(1);const auto state=manager.figureState(1);QCOMPARE(state->curves[0].points[1][1],1511.);QCOMPARE(state->basisLabels.size(),std::size_t(16));QCOMPARE(state->animation->values,data->values);
    }
    void playbackUsesSavedFramesAndStopsAtEnd(){
        penta::FigureManager manager(nullptr,false);manager.apply({animation()});penta::runtime::FigureAction play;play.kind=penta::runtime::FigureActionKind::SetAnimationPlaying;play.animationPlaying=true;manager.apply({play});QTRY_COMPARE_WITH_TIMEOUT(manager.figureState(1)->animationFrame,std::size_t(2),500);QTRY_VERIFY_WITH_TIMEOUT(!manager.figureState(1)->animationPlaying,500);auto* timer=manager.findChild<QTimer*>("fieldAnimationTimer");QVERIFY(timer&&!timer->isActive());
    }
    void loopPauseAndClosingReleaseTimer(){
        penta::FigureManager manager(nullptr,false);manager.apply({animation(true)});penta::runtime::FigureAction play;play.kind=penta::runtime::FigureActionKind::SetAnimationPlaying;play.animationPlaying=true;manager.apply({play});QTest::qWait(90);QVERIFY(manager.figureState(1)->animationPlaying);play.animationPlaying=false;manager.apply({play});QVERIFY(!manager.findChild<QTimer*>("fieldAnimationTimer")->isActive());play.animationPlaying=true;manager.apply({play});penta::runtime::FigureAction close;close.kind=penta::runtime::FigureActionKind::CloseAll;manager.apply({close});QTest::qWait(50);QCOMPARE(manager.figureCount(),0);
    }
    void invalidFramePreservesDisplayedSample(){
        penta::FigureManager manager(nullptr,false);manager.apply({animation()});QSignalSpy errors(&manager,&penta::FigureManager::error);penta::runtime::FigureAction select;select.kind=penta::runtime::FigureActionKind::SelectAnimationFrame;select.animationFrame=12;manager.apply({select});QCOMPARE(errors.count(),1);QCOMPARE(manager.figureState(1)->animationFrame,std::size_t(0));
    }
    void retainedRunGammaOverridesCurrentWorkspaceContext(){
        penta::FigureManager manager(nullptr,false);auto data=std::make_shared<penta::plotting::FieldAnimationData>(*frames());data->gamma=.25;auto action=animation();action.gamma=1;action.animation=data;manager.apply({action});const auto state=manager.figureState(1);QVERIFY(state);QCOMPARE(state->gamma,.25);QCOMPARE(state->animation->gamma,.25);
    }
    void replacingPlotDisarmsPlaybackAndKeepsCustomTitle(){
        penta::FigureManager manager(nullptr,false);manager.apply({animation()});penta::runtime::FigureAction title;title.kind=penta::runtime::FigureActionKind::SetTitle;title.text="A custom mathematical field";manager.apply({title});penta::runtime::FigureAction select;select.kind=penta::runtime::FigureActionKind::SelectAnimationFrame;select.animationFrame=1;manager.apply({select});QCOMPARE(manager.figureState(1)->title,QString("A custom mathematical field"));
        penta::runtime::FigureAction plot;plot.kind=penta::runtime::FigureActionKind::Plot;plot.algebraId="A_gamma_v1";plot.gamma=1;plot.dimensions=2;plot.axes={-1,-1,-1};plot.curves.push_back({{{0,0,0},{1,1,0}},"replacement"});manager.apply({plot});QVERIFY(!manager.figureState(1)->animation);QVERIFY(!manager.findChild<QTimer*>("fieldAnimationTimer")->isActive());QCOMPARE(manager.figureState(1)->curves[0].label,std::string("replacement"));
    }
};
PENTA_OFFSCREEN_TEST_MAIN(FieldAnimationWidgetTests)
#include "field_animation_widget_tests.moc"
