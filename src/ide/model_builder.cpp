#include "model_builder.hpp"
#include "model_settings.hpp"
#include "model_scene.hpp"
#include "science/model_preview.hpp"
#include <QTimer>
#include <QFileInfo>
#include "execution_coordinator.hpp"
#include "runtime/model_workspace.hpp"
#include <penta/builder_study.hpp>
#include <penta/transform_edit.hpp>
#include <penta/model_file.hpp>
#include <QCryptographicHash>
#include <QShortcut>
#include <QFile>
#include <QAction>
#include <QBuffer>
#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QScrollArea>
#include <QSplitter>
#include <QSet>
#include <QTabWidget>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <optional>
#include <stdexcept>

static void registerBuilderModels() {
    static const bool once=[] { Q_INIT_RESOURCE(model_templates); return true; }();
    (void)once;
}

namespace penta::ide {
namespace b=mp::builder;
namespace g=mp::gizmo;
namespace {
QString qs(const std::string& text) {return QString::fromStdString(text);}
using b::Model;
using b::Step;
using mp::scene::Pick;

QString diagnostics(const WorkResult& result) {
    if (!result.internalError.isEmpty()) return result.internalError;
    if (result.files.empty() || !result.files.front().execution) return QObject::tr("No calculation result.");
    const auto& run=*result.files.front().execution;
    if (run.ok()) return {};
    for (auto* messages:{&run.analysis.diagnostics,&run.runtimeDiagnostics})
        for (const auto& d:*messages) if (d.severity==language::Severity::Error)
        {
            const auto& src=result.files.front().snapshot.source;
            const auto end=std::min(d.span.offset,static_cast<std::size_t>(src.size()));
            const auto line=1+std::count(src.constData(),src.constData()+end,'\n');
            return QObject::tr("Line %1 · %2 · %3").arg(line).arg(qs(d.code),qs(d.message));
        }
    return QObject::tr("Study failed. Check the generated script.");
}

QString figureData(ModelScene& view,QSize size) {
    QBuffer buffer;
    if (!buffer.open(QIODevice::WriteOnly) || !view.renderFrame(size).save(&buffer,"PNG"))
        throw std::runtime_error("Could not encode the current view.");
    return QStringLiteral("data:image/png;base64,")+QString::fromLatin1(buffer.data().toBase64());
}
QString stats(ModelScene& view) {
    if (view.fieldIndex()<0) return {};
    const auto& f=view.fields().at(view.fieldIndex());
    const auto i=view.frame();
    const auto summary=view.summary();
    return QObject::tr("%1 (%2)   ·   t = %3   ·   Min %4   ·   Max %5   ·   Mean %6   ·   Integral %7")
        .arg(qs(f.name),qs(f.unit)).arg(f.times.at(i)).arg(summary.minimum,0,'g',8)
        .arg(summary.maximum,0,'g',8).arg(summary.mean,0,'g',8).arg(summary.integral,0,'g',8);
}
}

struct ModelBuilder::Ui {
    ModelBuilder& host;
    ExecutionCoordinator& worker;
    QString folder,filePath;
    QByteArray savedDigest;
    QAction *revertSaved,*includeResults;
    QMenu* deleteMenu;
    SourceSnapshot context;
    using Page=ModelSettings::Page;
    static constexpr int pageRole=Qt::UserRole+1;
    struct Draft { Model model; int focus=-1; Page page=Page::Object; };
    Draft draft;
    std::vector<Draft> history,future;
    QTreeWidget* tree;
    QCheckBox* showHistory;
    QAction *earlier,*later,*remove;
    QSet<QString> expandedBodies;
    std::vector<std::optional<g::BodyGroup>> groupsByStep;
    int previewFocus=-1;
    ModelSettings* form;
    enum Tab { Geometry, Mesh, Results, Source, Log };
    ModelScene *geometry,*mesh,*view,*compare;
    QCheckBox* through;
    QLabel* geoNote;
    QTimer debounce;
    bool filling=false,meshRun=false,awaitingPreview=false;
    quint64 previewId=0;
    std::shared_ptr<cad::ModelPreview> kernel=std::make_shared<cad::ModelPreview>();
    std::shared_ptr<mp::preview::Display> rendering;
    std::vector<std::size_t> owners;
    std::shared_ptr<b::Study> grid;
    QTabWidget* tabs;
    QSplitter* split;
    QPlainTextEdit *code,*messages;
    QLabel* status;
    QToolBar* bar;
    QToolButton *use,*save;
    QPushButton* stop;
    QAction *back,*forward,*pair;
    Model original;
    bool cancelled=false;
    quint64 request=0;
    std::size_t stepCount=0;
    std::shared_ptr<b::Study> pending;
    std::vector<QTreeWidgetItem*> leaves;

    QAction* command(QString title,QString id,std::function<void()> f) {
        auto* a=bar->addAction(title);
        a->setObjectName(id);
        connect(a,&QAction::triggered,&host,[this,f] {guard(f);});
        return a;
    }
    QToolButton* dropdown(QString title,QString id) {
        auto* button=new QToolButton(bar);
        button->setObjectName(id);
        button->setText(title+QStringLiteral("  "));
        button->setMenu(new QMenu(button));
        button->setPopupMode(QToolButton::InstantPopup);
        bar->addWidget(button);
        return button;
    }
    void guard(const std::function<void()>& f) {
        try {f();}
        catch(const std::exception& e) {note(QString::fromUtf8(e.what()),true);}
    }
    void note(QString text,bool error=false) {
        status->setText(text);
        status->setToolTip(text);
        status->setProperty("error",error);
        if (error) messages->appendPlainText(text);
    }
    Ui(ModelBuilder& dialog,ExecutionCoordinator& coordinator,QString path):
        host(dialog),worker(coordinator),folder(std::move(path)) {
        registerBuilderModels();
        auto reading=QFontDatabase::systemFont(QFontDatabase::GeneralFont);
        reading.setFamilies({"Segoe UI","Noto Sans","DejaVu Sans","Arial",reading.family()});
        reading.setStyleHint(QFont::SansSerif);
        reading.setStretch(QFont::Unstretched);
        reading.setWeight(QFont::Normal);
        if (reading.pointSizeF()>0 && reading.pointSizeF()<10) reading.setPointSizeF(10);
        host.setFont(reading);
        host.setWindowTitle(tr("Model Builder[*]"));
        host.setObjectName("modelBuilderDialog");
        host.setWindowFlag(Qt::WindowMaximizeButtonHint);
        auto* layout=new QVBoxLayout(&host);
        layout->setContentsMargins(8,8,8,8);
        bar=new QToolBar(&host);
        layout->addWidget(bar);
        auto* files=dropdown(tr("File"),"builderFile")->menu();
        auto item=[&](QString label,QString id,QKeySequence key,std::function<void()> f){
            auto* a=files->addAction(label);
            a->setObjectName(id);
            if(!key.isEmpty()){a->setShortcut(key);host.addAction(a);}
            connect(a,&QAction::triggered,&host,[this,f]{if(!request)guard(f);});
            return a;
        };
        item(tr("Open…"),"builderOpen",QKeySequence::Open,[this]{
            const auto file=QFileDialog::getOpenFileName(&host,tr("Open model"),directory(),modelFilter());
            if(!file.isEmpty() && canReplace())host.openModel(file);
        });
        files->addSeparator();
        item(tr("Save"),"builderSave",QKeySequence::Save,[this]{saveFile(false);});
        item(tr("Save As…"),"builderSaveAs",QKeySequence::SaveAs,[this]{saveFile(true);});
        includeResults=files->addAction(tr("Include mesh and results"));
        includeResults->setObjectName("builderIncludeResults");
        includeResults->setCheckable(true);
        includeResults->setChecked(true);
        includeResults->setToolTip(tr("Store the computed mesh and displayed fields in the model file when available."));
        files->addSeparator();
        revertSaved=item(tr("Revert to Saved"),"builderRevertSaved",{},[this]{
            if((draft.model==original && !form->changed()) ||
                QMessageBox::question(&host,tr("Revert to Saved"),tr("Discard your changes and reload the saved model?"),
                QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Discard)host.revertModel();
        });
        revertSaved->setEnabled(false);
        auto* models=dropdown(tr("New model"),"builderTemplates")->menu();
        const auto load=[this,models](QString title,QString id,QMenu* section=nullptr){
            auto* action=(section?section:models)->addAction(title);
            action->setObjectName(id);
            connect(action,&QAction::triggered,&host,[this,id]{
                if (!canReplace()) return;
                if (id=="blank") {host.readSource({});return;}
                QFile file(":/examples/multiphysics/"+id+"/"+id+".p");
                if (!file.open(QIODevice::ReadOnly)) {note(tr("Cannot open the model template."),true);return;}
                host.readSource(QString::fromUtf8(file.readAll()));
            });
        };
        load(tr("Blank model"),"blank");
        models->addSeparator();
        load(tr("Heated plate"),"builder-heated-plate");
        load(tr("Perforated plate"),"builder-perforated-plate");
        load(tr("Conducting block"),"builder-conducting-block");
        load(tr("Layered wall"),"builder-layered-wall");
        load(tr("Transient heat"),"builder-transient-heat");
        load(tr("Load sweep"),"builder-load-sweep");
        load(tr("Channel flow"),"builder-channel-flow");
        load(tr("Clamped beam"),"builder-solid-beam");
        load(tr("Joule heating"),"builder-joule-heating");
        load(tr("Block cross-section"),"builder-slice");
        load(tr("Weak equation"),"builder-weak-equation");
        load(tr("Channel startup"),"builder-pulse");
        models->addSeparator();
        load(tr("Heated sphere"),"builder-sphere");
        load(tr("Window cutout"),"builder-window");
        load(tr("Two-part assembly"),"builder-assembly");
        models->addSeparator();
        load(tr("Move and snap"),"builder-move");
        load(tr("Rotate a solid"),"builder-rotate");
        load(tr("Scale a solid"),"builder-scale");
        models->addSeparator();
        auto* cells=models->addMenu(tr("Electrochemistry and cells"));
        load(tr("Nernst equilibrium"),"ion-equilibrium",cells);
        load(tr("Selective ion diffusion"),"ion-membrane-diffusion",cells);
        load(tr("Electrical double layer"),"ion-double-layer",cells);
        load(tr("Electroosmotic channel"),"ion-electroosmosis",cells);
        cells->addSeparator();
        load(tr("Passive membrane charging"),"membrane-passive",cells);
        load(tr("Voltage clamp"),"membrane-voltage-clamp",cells);
        load(tr("Hodgkin–Huxley spike"),"membrane-action-potential",cells);
        load(tr("Markov channel"),"membrane-markov",cells);
        cells->addSeparator();
        load(tr("Nuclear calcium exchange"),"cell-nuclear-calcium",cells);
        load(tr("Branched cell kinetics"),"cell-branched-kinetics",cells);
        load(tr("Intracellular and extracellular transport"),"cell-electrodiffusion",cells);
        load(tr("Osmotic swelling"),"cell-osmotic-swelling",cells);
        auto* add=dropdown(tr("Add"),"builderAdd")->menu();
        QMap<QString,QMenu*> menus;
        for (const auto& preset:b::presets()) {
            auto*& menu=menus[qs(preset.group)];
            if (!menu) menu=add->addMenu(qs(preset.group));
            auto* action=menu->addAction(qs(preset.title));
            action->setObjectName("add_"+qs(preset.id));
            connect(action,&QAction::triggered,&host,[this,id=preset.id]{guard([&]{insert(id);});});
        }
        use=dropdown(tr("Use Selection"),"builderSelection");
        for (auto [title,id]:std::initializer_list<std::pair<QString,std::string>>{
            {tr("Create named selection"),""},{tr("Assign material"),"material"},
            {tr("Set fixed boundary"),"fixed"},{tr("Apply flux"),"flux"},
            {tr("Refine near pick…"),"refine"}}) {
            auto* a=use->menu()->addAction(title);
            a->setObjectName("picked_"+qs(id));
            connect(a,&QAction::triggered,&host,[this,id]{guard([&]{usePick(id);});});
        }
        bar->addSeparator();
        back=command(tr("Undo"),"builderUndo",[this]{restore(history,future);});
        forward=command(tr("Redo"),"builderRedo",[this]{restore(future,history);});
        earlier=command(tr("Earlier"),"builderUp",[this]{reorder(-1);});
        later=command(tr("Later"),"builderDown",[this]{reorder(1);});
        remove=command(tr("Remove"),"builderRemove",[this]{reorder(0);});
        bar->addSeparator();
        command(tr("Build Mesh"),"builderMesh",[this]{run(true);});
        command(tr("Solve"),"builderSolve",[this]{run(false);});
        command(tr("Run Checks"),"builderChecks",[this]{run(false,true);})
            ->setToolTip(tr("Run the complete script including checks and display calls"));
        pair=command(tr("Compare"),"builderCompare",[this]{comparison();});
        pair->setCheckable(true);
        save=dropdown(tr("Export"),"builderExport");
        for (auto [label,kind]:std::initializer_list<std::pair<QString,QString>>{
                {tr("Figure (PNG)…"),"png"},{tr("Simulation report (HTML)…"),"report"},{tr("Animation (HTML)…"),"animation"}}) {
            auto* a=save->menu()->addAction(label);
            connect(a,&QAction::triggered,&host,[this,kind]{
                const auto ext=kind=="png"?"png":"html";
                const auto file=QFileDialog::getSaveFileName(&host,tr("Export"),QDir(folder).filePath(kind+"."+ext),
                    kind=="png"?tr("PNG image (*.png)"):tr("HTML document (*.html)"));
                if (!file.isEmpty()) host.exportResult(file,kind);
            });
        }

        split=new QSplitter(&host);
        split->setChildrenCollapsible(false);
        layout->addWidget(split,1);
        auto* outline=new QWidget(split);
        auto* left=new QVBoxLayout(outline);
        left->setContentsMargins(0,0,0,0);
        showHistory=new QCheckBox(tr("Show Transformation History"),outline);
        showHistory->setObjectName("builderShowHistory");
        showHistory->setToolTip(tr("List each construction step separately. This changes only the tree view."));
        left->addWidget(showHistory);
        tree=new QTreeWidget(outline);
        left->addWidget(tree);
        connect(showHistory,&QCheckBox::toggled,&host,[this](bool checked){
            if (request || !ready()) {
                QSignalBlocker block(showHistory);
                showHistory->setChecked(!checked);
                return;
            }
            geometry->cancelDrag();
            rebuildTree(true);
        });
        auto expanded=[this](QTreeWidgetItem* item,bool open) {
            if (!item->childCount() || !item->data(0,Qt::UserRole).isValid()) return;
            const auto name=qs(draft.model.steps.at(item->data(0,Qt::UserRole).toInt()).name);
            if (open) expandedBodies.insert(name);
            else expandedBodies.remove(name);
        };
        connect(tree,&QTreeWidget::itemExpanded,&host,[expanded](auto* row){expanded(row,true);});
        connect(tree,&QTreeWidget::itemCollapsed,&host,[expanded](auto* row){expanded(row,false);});
        tree->setObjectName("modelTree");
        tree->setIndentation(13);
        tree->setContextMenuPolicy(Qt::CustomContextMenu);
        deleteMenu=new QMenu(tree);
        deleteMenu->setObjectName("builderItemMenu");
        auto* erase=deleteMenu->addAction(tr("Delete"));
        erase->setObjectName("builderDelete");
        erase->setShortcut(QKeySequence::Delete);
        erase->setShortcutContext(Qt::WidgetShortcut);
        tree->addAction(erase);
        connect(erase,&QAction::triggered,&host,[this]{if(!request)guard([this]{reorder(0);});});
        connect(tree,&QTreeWidget::customContextMenuRequested,&host,[this](QPoint pos){
            auto* row=tree->itemAt(pos);
            if(row && row->data(0,Qt::UserRole).isValid() && !row->data(0,pageRole).isValid())
                showDelete(row->data(0,Qt::UserRole).toInt(),tree->viewport()->mapToGlobal(pos));
        });
        // Keep line edits' own undo shortcuts while focus is in a property.
        for(auto* a:{back,forward}){
            a->setShortcut(a==back?QKeySequence::Undo:QKeySequence::Redo);
            a->setShortcutContext(Qt::WindowShortcut);
            host.addAction(a);
        }
        tree->setMinimumWidth(155);
        tree->setTextElideMode(Qt::ElideRight);
        form=new ModelSettings(split);
        form->setObjectName("builderSettings");
        tabs=new QTabWidget(split);
        tabs->setObjectName("builderViews");
        auto* geoPage=new QWidget(tabs);
        auto* geoLayout=new QVBoxLayout(geoPage);
        geoLayout->setContentsMargins(4,4,4,4);
        auto* geoLine=new QHBoxLayout;
        through=new QCheckBox(tr("Through selected step"),geoPage);
        through->setToolTip(tr("Display the CAD construction up to the selected geometry step."));
        through->setObjectName("builderThrough");
        geoLine->addWidget(through);
        geoLine->addStretch();
        auto* refreshButton=new QToolButton(geoPage);
        refreshButton->setText(tr("Refresh"));
        refreshButton->setToolTip(tr("Rebuild the geometry preview and reread imported CAD files."));
        refreshButton->setObjectName("builderRefresh");
        geoLine->addWidget(refreshButton);
        geoLayout->addLayout(geoLine);
        geometry=new ModelScene(geoPage);
        geometry->setObjectName("builderGeometry");
        geometry->setBodies({});
        geometry->enableTransforms();
        geometry->onTransform=[this](std::size_t body,const mp::gizmo::Transform& t){
            if(request || !validGeometry() || body>=owners.size())return;
            guard([&]{
                auto next=draft;
                next.focus=int(mp::gizmo::commit(next.model,owners[body],t));
                if(next.model!=draft.model) {
                    const auto page=int(owners[body])==draft.focus?draft.page:Page::Object;
                    change(std::move(next),page);
                }
            });
        };
        geometry->onContextMenu=[this](std::size_t body,QPoint pos){
            if(validGeometry() && body<owners.size())showDelete(int(owners[body]),pos);
        };
        geoLayout->addWidget(geometry,1);
        geoNote=new QLabel(geoPage);
        geoNote->setObjectName("builderGeometryNote");
        geoNote->setTextFormat(Qt::PlainText);
        geoNote->setWordWrap(true);
        geoNote->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        geoLayout->addWidget(geoNote);
        tabs->addTab(geoPage,tr("Geometry"));
        mesh=new ModelScene(tabs);
        mesh->setObjectName("builderMeshScene");
        tabs->addTab(mesh,tr("Mesh"));
        tabs->setTabToolTip(Mesh,tr("Build Mesh to inspect elements and pick regions or boundaries."));
        auto* canvas=new QSplitter(Qt::Vertical,tabs);
        view=new ModelScene(canvas);
        view->setObjectName("builderScene");
        compare=new ModelScene(canvas);
        compare->hide();
        compare->setObjectName("builderSecondScene");
        tabs->addTab(canvas,tr("Results"));
        tabs->setTabToolTip(Results,tr("Solve to inspect physical fields."));
        code=new QPlainTextEdit(tabs);
        code->setObjectName("builderSource");
        messages=new QPlainTextEdit(tabs);
        for(auto* box:{messages,code}) {
            box->setReadOnly(true);
            box->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        }
        tabs->addTab(code,tr("Generated script"));
        tabs->addTab(messages,tr("Study log"));
        split->setStretchFactor(2,1);
        split->setSizes({236,325,680});
        auto* footer=new QHBoxLayout;
        layout->addLayout(footer);
        status=new QLabel(&host);
        status->setTextFormat(Qt::PlainText);
        status->setWordWrap(true);
        status->setTextInteractionFlags(Qt::TextSelectableByMouse);
        status->setObjectName("builderStatus");
        status->setMaximumHeight(62);
        footer->addWidget(status,1);
        auto button=[&](QString label,QString id){
            auto* btn=new QPushButton(label,&host);
            btn->setObjectName(id);
            btn->setAutoDefault(false);
            footer->addWidget(btn);
            return btn;
        };
        debounce.setSingleShot(true);
        connect(&debounce,&QTimer::timeout,&host,[this]{startPreview();});
        connect(through,&QCheckBox::toggled,&host,[this]{queuePreview(0);});
        connect(refreshButton,&QToolButton::clicked,&host,[this]{queuePreview(0);});
        connect(tabs,&QTabWidget::currentChanged,&host,[this]{controls();});
        geometry->onBodyPicked=[this](const std::string& name){
            const auto& items=geometry->bodies();
            for(std::size_t i=0;i<items.size() && i<owners.size();++i) {
                if (items[i].name!=name || owners[i]>=leaves.size() || !ready()) continue;
                auto* row=leaves[owners[i]];
                tree->setCurrentItem(row);
                tree->scrollToItem(row);
                geometry->highlightBody(name);
                note(items[i].material.empty()?qs(name):tr("%1  ·  Material %2").arg(qs(name),qs(items[i].material)));
                break;
            }
        };
        form->onDraftChanged=[this]{
            if (filling || draft.focus<0) return;
            const auto& step=draft.model.steps[draft.focus];
            if (b::group(step)=="Geometry" || step.type=="real" || step.type=="string" ||
                step.type=="matrix" || step.call=="cadmesh" || step.call=="mpmaterial" || step.call=="mpselect") {
                tabs->setCurrentIndex(Geometry);
                queuePreview(220);
            }
            controls();
        };
        stop=button(tr("Cancel calculation"),"builderCancel");
        stop->hide();
        connect(stop,&QPushButton::clicked,&host,[this]{cancel();});
        auto* send=button(tr("Send to Editor"),"builderSend");
        connect(send,&QPushButton::clicked,&host,[this]{
            guard([&]{
                if (request || !ready()) return;
                if (draft.model.steps.empty()) {note(tr("Add a model step first."),true);return;}
                host.accept();
            });
        });
        connect(button(tr("Close"),"builderClose"),&QPushButton::clicked,&host,&QDialog::reject);
        connect(tree,&QTreeWidget::currentItemChanged,&host,[this](QTreeWidgetItem* row,QTreeWidgetItem* old){
            if(!row) return;
            if (!ready()) {QSignalBlocker block(tree);tree->setCurrentItem(old);return;}
            const auto id=row->data(0,Qt::UserRole);
            edit(id.isValid()?id.toInt():-1,Page(row->data(0,pageRole).toInt()));
        });
        form->onApply=[this]{
            if (draft.focus<0) return;
            auto next=editedDraft();
            if (next.model!=draft.model) change(std::move(next),draft.page);
            else {
                // An equivalent value (e.g. 360 degrees) needs no undo record.
                edit(draft.focus,draft.page);
                queuePreview(0);
            }
        };
        mesh->onPick=view->onPick=[this](const Pick& p) {
            const bool usable=p.kind!="probe" && tabs->currentIndex()==Mesh;
            use->setEnabled(usable);
            if (!usable && p.kind!="probe") note(tr("Choose Build Mesh before assigning tags or refining in CAD coordinates."));
            else note(tr("%1 %2   ·   tag %3   ·   (%4, %5, %6)   ·   value %7")
                .arg(qs(p.kind)).arg(p.index+1).arg(p.tag).arg(p.point[0]).arg(p.point[1]).arg(p.point[2]).arg(p.value));
        };
        view->onFrameChanged=[this]{
            if (!compare->isHidden() && compare->frameCount()==view->frameCount())
                compare->setFrame(view->frame());
        };
        connect(&worker,&ExecutionCoordinator::finished,&host,[this](const WorkResult& result){
            if (result.kind!=WorkKind::RunModel) return;
            if (previewId && result.requestId==previewId) {finishPreview(result);return;}
            if (!request || result.requestId!=request) return;
            busy(0);
            auto computed=std::move(pending);
            if (awaitingPreview) {awaitingPreview=false;queuePreview(0);}
            if (cancelled || result.cancelled) {note(tr("Calculation cancelled."));return;}
            const auto problem=diagnostics(result);
            if (!problem.isEmpty()) {note(problem,true);tabs->setCurrentIndex(Log);return;}
            guard([&]{
                messages->appendPlainText(tr("Completed %1 steps.").arg(stepCount));
                for (const auto& line:result.files.front().execution->output) messages->appendPlainText(qs(line));
                for (const auto& line:computed->notes) messages->appendPlainText(qs(line));
                if (!meshRun && grid && !grid->mesh.cells.empty() && mesh->mesh().cells.empty())
                    mesh->setData(std::move(grid->mesh),{});
                grid.reset();
                auto* target=meshRun?mesh:view;
                target->setData(std::move(computed->mesh),std::move(computed->fields));
                controls();
                tabs->setCurrentIndex(meshRun?Mesh:Results);
                note(tr("Points %1 · Cells %2 · Fields %3 · Frames %4")
                    .arg(target->mesh().points.size()).arg(target->mesh().cells.size())
                    .arg(target->fields().size()).arg(meshRun?0:target->frameCount()));
                if (!computed->notes.empty()) note(qs(computed->notes.front()));
            });
        });
        host.resize(QSize(1350,790).boundedTo(host.screen()->availableGeometry().size()-QSize(24,64)));
    }
    void controls() {
        const bool current=!form->changed();
        host.setWindowModified(!current || draft.model!=original);
        geometry->setEditingEnabled(validGeometry());
        const bool canMesh=current && !mesh->mesh().cells.empty();
        const bool solved=current && !view->fields().empty();
        tabs->setTabEnabled(Mesh,canMesh);
        tabs->setTabEnabled(Results,solved);
        const auto tab=tabs->currentIndex();
        if(tab!=Results){view->pause();compare->pause();}
        pair->setEnabled(tab==Results && solved);
        const auto hit=mesh->selection();
        use->setEnabled(tab==Mesh && canMesh && hit && hit->kind!="probe");
        save->setEnabled((tab==Geometry && validGeometry()) ||
            (tab==Mesh && canMesh) || (tab==Results && solved));
        auto actions=save->menu()->actions();
        actions.at(1)->setEnabled(tab==Results && solved);
        actions.at(2)->setEnabled(tab==Results && solved && view->frameCount()>1);
    }
    bool validGeometry() const {
        return !previewId && !debounce.isActive() && !geometry->bodies().empty() &&
            !host.property("previewError").toBool() && !form->changed();
    }
    void stopPreview() {
        debounce.stop();
        if(previewId) worker.cancel();
        previewId=0;
        rendering.reset();
        host.setProperty("previewing",false);
    }
    void previewInfo(QString info,bool error=false) {
        host.setProperty("previewError",error);
        geoNote->setStyleSheet(error?QStringLiteral("color:#ae4217"):QString());
        geoNote->setText(info);
        geoNote->setToolTip(info);
    }
    void queuePreview(int ms) {
        if(request){awaitingPreview=true;return;}
        stopPreview();
        host.setProperty("previewing",true);
        previewInfo(tr("Updating geometry…"));
        geometry->setEnabled(false);
        debounce.start(ms);
        controls();
    }
    void previewFailed(const QString& text) {
        geometry->setEnabled(false);
        host.setProperty("previewing",false);
        previewInfo((geometry->bodies().empty()?tr("Preview unavailable. "):tr("Showing the last valid geometry. "))+text,true);
        controls();
    }
    void startPreview() {
        if(request){awaitingPreview=true;return;}
        try {
            const bool dirty=form->changed() && draft.focus>=0;
            auto preview=dirty?editedDraft():draft;
            if (dirty) preview.model=b::parse(b::source(preview.model));
            previewFocus=preview.focus;
            const auto throughStep=through->isChecked() && preview.focus>=0 &&
                b::group(preview.model.steps.at(preview.focus))=="Geometry"?std::size_t(preview.focus):mp::scene::noIndex;
            const auto path=context.projectPath.isEmpty()?context.path:context.projectPath;
            const auto dir=QDir(path.isEmpty()?folder:QFileInfo(path).absolutePath()).filesystemPath();
            rendering=std::make_shared<mp::preview::Display>();
            previewId=worker.previewGeometry([model=std::move(preview.model),out=rendering,cache=kernel,dir,throughStep]
                (const std::atomic_bool& cancel) {
                *out=cache->build(model,dir,throughStep,[&cancel]{
                    if (cancel.load()) throw std::runtime_error("Preview cancelled.");
                });
            });
        } catch(const std::exception& e) {previewFailed(QString::fromUtf8(e.what()));}
    }
    void highlight() {
        const int focus=form->changed()?previewFocus:draft.focus;
        if (focus<0) {geometry->highlightBody({});return;}
        const auto& items=geometry->bodies();
        const auto n=std::count(owners.begin(),owners.end(),std::size_t(focus));
        if(n==1) {
            const auto i=std::find(owners.begin(),owners.end(),std::size_t(focus))-owners.begin();
            geometry->highlightBody(items.at(i).name);
        } else if(n==0) geometry->highlightBody({});
    }
    void finishPreview(const WorkResult& result) {
        previewId=0;
        auto data=std::move(rendering);
        if (result.cancelled || !result.internalError.isEmpty()) {
            previewFailed(result.cancelled?tr("Preview cancelled."):result.internalError);
            return;
        }
        try {
            geometry->setBodies(std::move(data->bodies),data->steps);
            owners=std::move(data->steps);
            highlight();
            geometry->setEnabled(true);
            host.setProperty("previewing",false);
            QString info;
            if (!owners.empty()) {
                info=form->changed()?tr("Preview only. Apply to keep these settings or Revert to restore them."):
                    tr("Select a body to edit its shape. Build Mesh to pick simulation boundaries.");
                if (!data->notes.empty()) info+=" "+qs(data->notes.front());
            }
            previewInfo(info);
            controls();
        } catch (const std::exception& e) {previewFailed(QString::fromUtf8(e.what()));}
    }
    bool ready() {
        if (!form->changed()) return true;
        note(tr("Apply or revert the edited settings before continuing."),true);
        return false;
    }
    QString directory() const {
        if(!filePath.isEmpty())return QFileInfo(filePath).absolutePath();
        if(!context.projectPath.isEmpty())return QFileInfo(context.projectPath).absolutePath();
        if(!context.path.isEmpty())return QFileInfo(context.path).absolutePath();
        return folder;
    }
    static QString modelFilter() {return tr("Pentarnion multiphysics model (*.pmp)");}
    void documentPath(const QString& path,QByteArray digest) {
        filePath=path;
        savedDigest=std::move(digest);
        revertSaved->setEnabled(!path.isEmpty());
        host.setWindowTitle(path.isEmpty()?tr("Model Builder[*]"):
            tr("%1[*] — Model Builder").arg(QFileInfo(path).fileName()));
        host.setWindowModified(false);
    }
    bool saveFile(bool choose){
        if(request || !ready())return false;
        auto file=filePath;
        if(choose || file.isEmpty()){
            QFileDialog dlg(&host,tr("Save model"),directory(),modelFilter());
            dlg.setAcceptMode(QFileDialog::AcceptSave);
            dlg.setDefaultSuffix("pmp");
            dlg.selectFile(file.isEmpty()?QStringLiteral("model.pmp"):QFileInfo(file).fileName());
            if(!dlg.exec() || dlg.selectedFiles().isEmpty())return false;
            file=dlg.selectedFiles().first();
        }
        return host.saveModel(file,includeResults->isChecked());
    }
    bool canReplace() {
        if(request)return false;
        if(draft.model==original && !form->changed())return true;
        const auto choice=QMessageBox::question(&host,tr("Unsaved model"),
            form->changed()?tr("The settings have unapplied edits. Cancel to apply them or discard the draft."):
                            tr("Save changes to this model before continuing?"),
            (form->changed()?QMessageBox::NoButton:QMessageBox::Save)|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
        return choice==QMessageBox::Discard || (choice==QMessageBox::Save && saveFile(false));
    }
    void busy(quint64 id) {
        request=id;
        host.setProperty("calculating",bool(id));
        split->setEnabled(!id);
        bar->setEnabled(!id);
        stop->setVisible(id!=0);
    }
    void cancel() {
        if (!request || cancelled) return;
        cancelled=true;
        worker.cancel();
        note(tr("Cancelling calculation…"));
    }
    void clearResults() {
        view->clear();
        compare->clear();
        compare->hide();
        pair->setChecked(false);
        pair->setEnabled(false);
        save->setEnabled(false);
        use->setEnabled(false);
        messages->clear();
    }
    void comparison() {
        if (!pair->isChecked()) {compare->hide();return;}
        compare->setData(view->mesh(),view->fields());
        if (view->fields().size()>1) compare->setFieldIndex(view->fieldIndex()==0?1:0);
        compare->setFrame(view->frame());
        compare->show();
        tabs->setCurrentIndex(Results);
    }
    const g::BodyGroup* body(int i) const {
        if (i<0 || i>=int(groupsByStep.size()) || !groupsByStep[i]) return nullptr;
        return &*groupsByStep[i];
    }
    Step visibleStep(int i) const {
        const auto& steps=draft.model.steps;
        const auto* group=body(i);
        if (!group) return steps.at(i);
        auto step=steps.at(group->first);
        step.name=steps[group->last].name;
        step.type=steps[group->last].type;
        return step;
    }
    // Suggest only public outputs for subsequent Booleans and meshes.
    // Keep the full program for actual validation, preview and execution.
    Model visibleContext(int before) const {
        Model context;
        for (int i=0;i<before;++i) {
            const auto* group=body(i);
            if (!group || int(group->last)==i) context.steps.push_back(visibleStep(i));
        }
        return context;
    }
    Draft editedDraft() const {
        auto next=draft;
        const auto* group=body(draft.focus);
        if (!group) next.model.steps.at(draft.focus)=form->step();
        else if (draft.page==Page::Object || draft.page==Page::Dimensions) {
            auto step=form->step();
            auto& original=next.model.steps.at(group->first);
            if (group->first!=group->last) {
                // The compact form uses the public output name. Keep the
                // source alias and every downstream expression intact.
                step.name=original.name;
                step.type=original.type;
            }
            original=std::move(step);
        } else next.focus=int(g::setPlacement(next.model,*group,form->placement()));
        return next;
    }
    void edit(int index,Page page=Page::Object,bool switching=false) {
        const auto* group=body(index);
        const int old=draft.focus;
        if (group) index=int(group->last);
        draft.focus=index;
        // Remember the property when briefly inspecting its raw operations.
        draft.page=(group || switching)?page:Page::Object;
        if (!group) page=Page::Object;
        const bool step=index>=0 && page==Page::Object;
        earlier->setEnabled(step && (group?int(group->first):index)>0);
        later->setEnabled(step && index+1<int(draft.model.steps.size()));
        remove->setEnabled(step);
        if (index<0) {form->clear();highlight();through->setChecked(false);return;}
        filling=true;
        const auto selected=visibleStep(index);
        if (group && page!=Page::Object && page!=Page::Dimensions)
            form->editPlacement(page,selected,group->placement);
        else
            form->edit(selected,visibleContext(group?int(group->first):index),group && group->first!=group->last);
        filling=false;
        highlight();
        if (b::group(selected)=="Geometry") {
            if (!switching) tabs->setCurrentIndex(Geometry);
            if (through->isChecked() && old!=index) queuePreview(0);
        } else if(through->isChecked()) through->setChecked(false);
    }
    void refresh() {
        clearResults();
        mesh->clear();
        tabs->setCurrentIndex(Geometry);
        back->setEnabled(!history.empty());
        forward->setEnabled(!future.empty());
        code->setPlainText(qs(b::source(draft.model)));
        rebuildTree(false);
        note(tr("Add a step or choose a template. Build Mesh to pick entities, or Solve to inspect fields."));
        queuePreview(0);
    }

    // Rebuild the projection only. Switching history must preserve numerical
    // snapshots, the selected view, unsaved state and both undo stacks.
    void rebuildTree(bool switching) {
        QSignalBlocker block(tree);
        tree->clear();
        const bool raw=showHistory->isChecked();
        tree->setHeaderHidden(!raw);
        if (raw) tree->setHeaderLabel(tr("Model  ·  execution order"));
        const auto count=draft.model.steps.size();
        leaves.assign(count,nullptr);
        groupsByStep.assign(count,std::nullopt);
        if (!raw) {
            for (const auto& group:g::bodyGroups(draft.model))
                for (auto k=group.first;k<=group.last;++k) groupsByStep[k]=group;
        }
        QMap<QString,QTreeWidgetItem*> groups;
        auto* root=new QTreeWidgetItem(tree,{tr("Model")});
        auto section=[&](QString label,QTreeWidgetItem* parent) {
            auto* item=new QTreeWidgetItem(parent,{label});
            auto font=item->font(0);font.setBold(true);item->setFont(0,font);
            groups.insert(label,item);
            return item;
        };
        auto* global=section(tr("Global Definitions"),root);
        for(auto key:{"Parameters","Variables","Functions"})section(key,global);
        auto* component=section(tr("Component 1"),root);
        groups["Component"]=section(tr("Definition"),component);
        for(auto key:{"Geometry","Mesh","Selections","Materials","Physics","Boundary Conditions","Multiphysics Couplings"})
            section(key,component);
        section("Studies",root);
        auto* results=section("Results",root);
        auto* derived=section(tr("Derived Values"),results);
        auto* plots=section(tr("Plots"),results);
        bool solved=false;
        std::vector<QTreeWidgetItem*> objects;
        for (int i=0;i<int(count);++i) {
            const auto* object=body(i);
            if (object && int(object->last)!=i) continue;
            const auto step=visibleStep(i);
            const auto group=qs(b::group(step));
            auto* parent=groups.value(group,root);
            if (solved && (group=="Variables" || group=="Parameters" ||
                           (group=="Results" && !step.name.empty()))) parent=derived;
            if (group=="Results" && step.name.empty() && step.call!="assert" &&
                step.call!="display") parent=plots;
            if (step.call=="mpsolve" || step.call=="mpweaksolve" || step.call=="mpsweep" ||
                step.call=="mpions" || step.call=="mpmembrane" || step.call=="mpcell") solved=true;
            const auto prefix=raw?QString::number(i+1)+"   ":QString();
            auto* row=new QTreeWidgetItem(parent,{prefix+qs(b::title(step))});
            row->setToolTip(0,qs(b::statement(step)).toHtmlEscaped());
            row->setData(0,Qt::UserRole,i);
            leaves[i]=row;
            if (!object) continue;
            objects.push_back(row);
            for (auto j=object->first;j<object->last;++j) leaves[j]=row;
            if (object->first!=object->last)
                row->setToolTip(0,tr("Expand to edit this body. Show Transformation History lists its %1 construction steps.").arg(object->last-object->first+1));
            auto property=[&](Page page,QString label,QString hint) {
                auto* child=new QTreeWidgetItem(row,{label});
                child->setData(0,Qt::UserRole,i);
                child->setData(0,pageRole,int(page));
                child->setToolTip(0,hint);
            };
            property(Page::Dimensions,tr("Dimensions"),tr("Edit the original shape parameters and expressions."));
            property(Page::Position,tr("Position"),tr("Set the reference point in model units."));
            property(Page::Rotation,tr("Rotation"),tr("Set the total rotation in degrees."));
            property(Page::Scale,tr("Scale"),tr("Set the total uniform scale factor."));
        }
        tree->expandAll();
        for (auto* row:objects) {
            const auto i=row->data(0,Qt::UserRole).toInt();
            row->setExpanded(expandedBodies.contains(qs(draft.model.steps[i].name)));
        }
        plots->setExpanded(false);
        plots->setHidden(!plots->childCount());
        derived->setHidden(!derived->childCount());
        if (draft.focus>=0) {
            auto* selected=leaves.at(draft.focus);
            if (selected->childCount() && draft.page!=Page::Object) {
                selected=selected->child(int(draft.page)-1);
                expandedBodies.insert(qs(draft.model.steps[selected->data(0,Qt::UserRole).toInt()].name));
            }
            selected->parent()->setExpanded(true);
            tree->setCurrentItem(selected);
            tree->scrollToItem(selected);
        }
        edit(draft.focus,draft.page,switching);
    }
    void change(Draft next,Page page=Page::Object) {
        next.page=page;
        next.model=b::parse(b::source(next.model));
        if (history.size()>=40) history.erase(history.begin());
        history.push_back(std::move(draft));
        future.clear();
        draft=std::move(next);
        refresh();
        note(tr("Draft updated. Rebuild the mesh or solve to refresh results."));
    }
    void restore(std::vector<Draft>& from,std::vector<Draft>& to) {
        if (request || geometry->cancelDrag() || from.empty() || !ready()) return;
        to.push_back(std::move(draft));
        draft=std::move(from.back());
        from.pop_back();
        refresh();
    }
    void showDelete(int index,QPoint pos) {
        if(request || index<0 || index>=int(leaves.size()) || !ready())return;
        tree->setCurrentItem(leaves[index]);
        if(draft.focus==index)deleteMenu->popup(pos);
    }
    void reorder(int delta) {
        if (request || !ready() || draft.focus<0 || (body(draft.focus) && draft.page!=Page::Object)) return;
        auto next=draft;
        auto& steps=next.model.steps;
        const auto* item=body(draft.focus);
        const int first=item?int(item->first):draft.focus;
        const int end=draft.focus+1;
        if (!delta) {
            steps.erase(steps.begin()+first,steps.begin()+end);
            next.focus=std::min(first,int(steps.size())-1);
        } else if (delta<0) {
            if (!first) return;
            const auto* previous=body(first-1);
            const int start=previous?int(previous->first):first-1;
            std::rotate(steps.begin()+start,steps.begin()+first,steps.begin()+end);
            next.focus-=first-start;
        } else {
            if (end>=int(steps.size())) return;
            const auto* following=body(end);
            const int stop=following?int(following->last)+1:end+1;
            std::rotate(steps.begin()+first,steps.begin()+end,steps.begin()+stop);
            next.focus+=stop-end;
        }
        change(std::move(next));
    }

    // A step's tree group is presentation only. Insert all declarations
    // before their consumers and preserve the user's explicit source order.
    int position(const std::string& id) const {
        const auto& steps=draft.model.steps;
        const auto end=int(steps.size());
        const auto it=std::find_if(b::presets().begin(),b::presets().end(),[&](const auto& p){return p.id==id;});
        if (it==b::presets().end()) throw std::invalid_argument("Unknown step.");
        const auto& group=it->group;
        if (group=="Results") return end;
        if (id=="scalar" || id=="variable" || id=="formula") {
            int i=0;
            while(i<end && steps[i].type!="record" && !steps[i].name.empty()) ++i;
            return i;
        }
        for(int i=0;i<end;++i) {
            const auto& s=steps[i];
            if (group=="Geometry" && s.call=="cadmesh") return i;
            if (group=="Mesh" && s.call=="mpcomponent") return i;
            if (group=="Selections" && (s.call=="mpmaterial" || s.call=="mpfield" || s.call=="mpphysics")) return i;
            if ((group=="Materials" || id=="mpparameter") && (s.call=="mpfield" || s.call=="mpphysics")) return i;
            if (group=="Physics" && s.call=="mpboundary") return i;
            if (group!="Studies" && (s.call=="mpstudy" || s.call=="mpweaksolve" ||
                s.call=="mpions" || s.call=="mpmembrane" || s.call=="mpcell")) return i;
            if (s.call=="figure" || s.call=="mpplot" || s.call=="cadplot") return i;
        }
        return end;
    }
    void insert(const std::string& id) {
        if (!ready())return;
        Draft next=draft;
        const auto at=position(id);
        auto& steps=next.model.steps;
        auto s=b::preset(id,visibleContext(at));
        if (id=="cadread") {
            auto file=QFileDialog::getOpenFileName(&host,tr("Import geometry"),folder,
                tr("CAD geometry (*.step *.stp *.iges *.igs *.brep)"));
            if (file.isEmpty())return;
            s.args.at(0)="\""+QDir::fromNativeSeparators(file).replace("\"","\\\"").toStdString()+"\"";
        }
        const bool geometry=b::group(s)=="Geometry";
        const bool attach=geometry && at<int(steps.size()) && steps[at].call=="cadmesh" &&
            !steps[at].args.empty() && std::find(s.args.begin(),s.args.end(),steps[at].args[0])!=s.args.end();
        if (attach) steps[at].args[0]=s.name;
        steps.insert(steps.begin()+at,std::move(s));
        next.focus=at;
        change(std::move(next));
        if (geometry && !attach)
            note(tr("Use this shape as the input to a mesh or a Boolean operation."));
    }
    void usePick(const std::string& id) {
        if (!ready()) return;
        const auto pick=mesh->selection();
        if (tabs->currentIndex()!=Mesh || !pick || pick->kind=="probe")
            throw std::invalid_argument("Build the mesh and pick an entity.");
        Draft next=draft;
        auto& steps=next.model.steps;
        if (id=="refine") {
            bool ok=false;
            const auto size=QInputDialog::getDouble(&host,tr("Refine mesh"),tr("Target edge length near pick (CAD units)"),
                0.05,1e-10,1e9,10,&ok);
            if (!ok) return;
            auto it=std::find_if(steps.rbegin(),steps.rend(),[](const auto& s){return s.call=="cadmesh";});
            if (it==steps.rend()) return;
            next.focus=int(it.base()-steps.begin())-1;
            b::refine(*it,*pick,size);
        } else {
            if (!id.empty() && pick->kind!=(id=="material"?"region":"boundary"))
                throw std::invalid_argument("Pick a domain for a material or a boundary for a load.");
            const auto pos=position(id.empty()?pick->kind:id);
            Model prefix{{steps.begin(),steps.begin()+pos},{}};
            if (std::none_of(prefix.steps.begin(),prefix.steps.end(),[](const auto& s){return s.call=="mpcomponent";}))
                throw std::invalid_argument("Add a model and a component before assigning selections.");
            auto sel=b::selection(prefix,*pick);
            steps.insert(steps.begin()+pos,sel);
            next.focus=pos;
            if (!id.empty()) {
                prefix.steps.push_back(sel);
                auto operation=id;
                if (id=="fixed" || id=="flux") {
                    const auto field=std::find_if(prefix.steps.rbegin(),prefix.steps.rend(),[](const auto& step){
                        return step.call=="mpphysics" || step.call=="mpfield" || step.call=="mpunknown";
                    });
                    if (field==prefix.steps.rend()) throw std::invalid_argument("Add a field before prescribing a boundary condition.");
                    const bool weak=field->call=="mpunknown";
                    const auto kind=field->call=="mpphysics"?field->args.at(1):std::string{};
                    const bool flow=kind=="\"creeping_flow\"" || kind=="\"laminar_flow\"";
                    if (id=="flux" && (weak || flow || kind=="\"solid_mechanics\""))
                        throw std::invalid_argument("Create the selection, then add a natural load for this physics interface.");
                    if (weak) operation="mpessential";
                    if (flow) operation="no_slip";
                }
                auto applied=b::preset(operation,prefix);
                applied.args.at(2)=sel.args.at(1);
                steps.insert(steps.begin()+pos+1,std::move(applied));
                ++next.focus;
            }
        }
        change(std::move(next));
    }
    void run(bool meshOnly,bool checks=false) {
        if (request || !ready())return;
        const auto study=b::prepare(draft.model,meshOnly,checks);
        stepCount=study.program.steps.size();
        SourceSnapshot snapshot=context;
        if (snapshot.path.isEmpty()) snapshot.path=QDir(folder).filePath("builder.p");
        snapshot.source=QByteArray::fromStdString(b::source(study.program));
        awaitingPreview=debounce.isActive() || previewId;
        stopPreview();
        meshRun=meshOnly;
        if (meshOnly) mesh->clear();
        clearResults();
        controls();
        pending=std::make_shared<b::Study>();
        grid=std::make_shared<b::Study>();
        const bool needMesh=!meshOnly && mesh->mesh().cells.empty() && !study.grid.empty();
        snapshot.inspectModel=[study,dest=pending,raw=grid,needMesh](const runtime::ModelWorkspace& view){
            auto table=[&](std::string_view key){
                auto t=view.table(key);
                return b::Table{t.rows,t.columns,std::move(t.data)};
            };
            *dest=b::inspect(study,{table,view.text,view.keys});
            if (needMesh) {
                b::Request gridOnly;
                gridOnly.grid=study.grid;
                try {*raw=b::inspect(gridOnly,{table,view.text,view.keys});}
                catch (const std::invalid_argument&) {
                    dest->notes.push_back("Use Build Mesh for the original CAD grid.");
                }
            }
        };
        cancelled=false;
        busy(worker.submit(WorkKind::RunModel,{std::move(snapshot)}));
        note(meshOnly?tr("Building the mesh…"):tr("Solving the current model…"));
    }
};
ModelBuilder::ModelBuilder(ExecutionCoordinator& worker,QString path,QWidget* parent)
    :QDialog(parent),ui(std::make_unique<Ui>(*this,worker,std::move(path))) {
    ui->refresh();
}
ModelBuilder::~ModelBuilder() {
    ui->stopPreview();
    ui->cancel();
    disconnect(&ui->worker,nullptr,this,nullptr);
    disconnect(ui->tree,nullptr,this,nullptr);
}
void ModelBuilder::reject(){
    if(ui->geometry->cancelDrag())return;
    if (ui->request) {ui->cancel();return;}
    if (ui->canReplace()) QDialog::reject();
}
bool ModelBuilder::readSource(const QString& src) {
    if (ui->request) return false;
    try {
        auto model=b::parse(src.toStdString());
        (void)b::source(model);
        const auto focus=model.steps.empty()?-1:0;
        ui->stopPreview();
        ui->geometry->clear();
        ui->owners.clear();
        ui->kernel=std::make_shared<cad::ModelPreview>();
        {QSignalBlocker block(ui->through);ui->through->setChecked(false);}
        ui->expandedBodies.clear();
        ui->draft={std::move(model),focus};
        ui->history.clear();
        ui->future.clear();
        ui->original=ui->draft.model;
        ui->context={};
        ui->documentPath({},{});
        ui->includeResults->setChecked(true);
        ui->refresh();
        return true;
    } catch(const std::exception& e) {
        ui->note(tr("%1 Keep procedural scripts in the editor.").arg(QString::fromUtf8(e.what())),true);
        ui->tabs->setCurrentIndex(Ui::Log);
        return false;
    }
}
bool ModelBuilder::readDocument(const SourceSnapshot& document) {
    if (!readSource(QString::fromUtf8(document.source))) return false;
    ui->context.algebraId=document.algebraId;
    ui->context.gamma=document.gamma;
    ui->context.languageVersion=document.languageVersion;
    ui->context.path=document.path;
    ui->context.projectPath=document.projectPath;
    return true;
}
QString ModelBuilder::script() const {return qs(b::source(ui->draft.model));}
namespace {
QByteArray modelDigest(QByteArrayView data) {
    return QCryptographicHash::hash(data,QCryptographicHash::Sha256);
}
QString pmpPath(const QString& file) {
    const QFileInfo info(file);
    if(info.suffix().compare("pmp",Qt::CaseInsensitive)!=0)
        throw std::invalid_argument("Choose a Pentarnion model with the .pmp extension.");
    return info.absoluteFilePath();
}
}
QString ModelBuilder::modelPath() const {return ui->filePath;}
QString ModelBuilder::statusMessage() const {return ui->status->text();}
bool ModelBuilder::saveModel(const QString& file,bool includeResults) {
    if(ui->request || !ui->ready())return false;
    try {
        const auto path=pmpPath(file);
        b::ModelFile doc;
        doc.model=ui->draft.model;
        doc.languageVersion=ui->context.languageVersion.toStdString();
        doc.algebraId=ui->context.algebraId.toStdString();
        doc.gamma=ui->context.gamma;
        if(includeResults){
            if(!ui->mesh->mesh().cells.empty())doc.mesh=ui->mesh->mesh();
            if(!ui->view->fields().empty()){
                doc.resultMesh=ui->view->mesh();
                doc.fields=ui->view->fields();
            }
        }
        const auto bytes=b::encode(doc);
        const QByteArrayView contents(bytes.data(),qsizetype(bytes.size()));
        QSaveFile out(path);
        out.setDirectWriteFallback(false);
        if(!out.open(QIODevice::WriteOnly) || out.write(contents.data(),contents.size())!=contents.size()){
            ui->note(tr("Cannot save the model. %1").arg(out.errorString()),true);
            return false;
        }
        if(!ui->filePath.isEmpty() && (path==ui->filePath || QFileInfo(path)==QFileInfo(ui->filePath))){
            QFile current(path);
            QCryptographicHash digest(QCryptographicHash::Sha256);
            if(!current.open(QIODevice::ReadOnly) || current.size()>qint64(b::maxFileBytes) ||
                !digest.addData(&current) || digest.result()!=ui->savedDigest){
                ui->note(tr("The model changed on disk or was removed. Use Save As to keep your edits in another file."),true);
                return false;
            }
        }
        if(!out.commit()){
            ui->note(tr("Cannot replace the model. %1").arg(out.errorString()),true);
            return false;
        }
        ui->original=ui->draft.model;
        ui->documentPath(path,modelDigest(contents));
        ui->includeResults->setChecked(includeResults);
        ui->note(tr("Saved %1. Keep any external CAD files with the model.").arg(QFileInfo(path).fileName()));
        return true;
    } catch(const std::exception& e){
        ui->note(tr("Cannot save model. %1").arg(QString::fromUtf8(e.what())),true);
        return false;
    }
}
bool ModelBuilder::openModel(const QString& file) {
    if(ui->request)return false;
    try {
        const auto path=pmpPath(file);
        QFile in(path);
        if(!in.open(QIODevice::ReadOnly)){ui->note(in.errorString(),true);return false;}
        const auto length=in.size();
        if(length<0 || length>qint64(b::maxFileBytes))throw std::invalid_argument("The model exceeds the 256 MiB file limit.");
        const auto bytes=in.read(length+1);
        if(in.error()!=QFile::NoError){ui->note(in.errorString(),true);return false;}
        if(bytes.size()!=length)throw std::invalid_argument("The file changed while it was being read.");
        auto doc=b::decode({bytes.constData(),std::size_t(bytes.size())});
        // Validate the entire archive, including the numerical snapshots,
        // before replacing the draft. Only CAD preview runs automatically.
        SourceSnapshot snapshot;
        snapshot.path=path;
        snapshot.source=QByteArray::fromStdString(b::source(doc.model));
        snapshot.languageVersion=qs(doc.languageVersion);
        snapshot.algebraId=qs(doc.algebraId);
        snapshot.gamma=doc.gamma;
        if(!readDocument(snapshot))return false;
        if(doc.mesh)ui->mesh->setData(std::move(*doc.mesh),{});
        if(doc.resultMesh)ui->view->setData(std::move(*doc.resultMesh),std::move(doc.fields));
        ui->documentPath(path,modelDigest(bytes));
        ui->controls();
        ui->note(doc.resultMesh?tr("Opened saved results. Solve again after changing external CAD files."):
            doc.mesh?tr("Opened saved mesh. Choose Mesh to inspect it."):tr("Model opened. Build Mesh or Solve when ready."));
        return true;
    } catch(const std::exception& e){
        ui->note(tr("Cannot open model. %1").arg(QString::fromUtf8(e.what())),true);
        return false;
    }
}
bool ModelBuilder::revertModel(){
    return !ui->filePath.isEmpty() && openModel(ui->filePath);
}

bool ModelBuilder::exportResult(const QString& path,const QString& kind) {
    const auto tab=ui->tabs->currentIndex();
    auto& view=*(tab==Ui::Geometry?ui->geometry:tab==Ui::Mesh?ui->mesh:ui->view);
    if (ui->request || !ui->ready() || tab>Ui::Results || (tab!=Ui::Results && kind!="png")) return false;
    if (tab==Ui::Geometry?!ui->validGeometry():view.mesh().points.empty()) return false;
    view.pause();
    ui->compare->pause();
    const int saved=view.frame();
    try {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) throw std::runtime_error(file.errorString().toStdString());
        if (kind=="png") {
            if (!view.renderFrame({2400,1600}).save(&file,"PNG")) throw std::runtime_error("Image encoding failed.");
        } else {
            auto write=[&](const QString& html){
                const auto utf=html.toUtf8();
                if (file.write(utf)!=utf.size()) throw std::runtime_error("Could not write the complete report.");
            };
            write(QStringLiteral("<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
                "<title>Pentarnion Studio model</title><style>body{margin:2em auto;padding:0 1em;max-width:68em;color:#142d40;font:16px/1.5 system-ui}"
                "h1,h2{color:#095d70}img{width:100%}pre{overflow:auto;padding:1em;background:#f3f7fa}"
                "button,input{vertical-align:middle}input{width:65%}</style><h1>Pentarnion Studio</h1>"));
            if (kind=="animation") {
                const int frames=view.frameCount();
                if (frames<2 || frames>500) throw std::invalid_argument("Choose a transient field with 2 to 500 saved frames.");
                QProgressDialog progress(tr("Rendering animation…"),tr("Cancel"),0,frames,this);
                progress.setWindowModality(Qt::WindowModal);
                write("<button id='play'>Play</button> <input type='range' aria-label='Frame' min='0' value='0' id='slider' max='"
                    +QString::number(frames-1)+"'>");
                for(int i=0;i<frames;++i) {
                    progress.setValue(i);
                    if (progress.wasCanceled()) throw std::runtime_error("Animation cancelled.");
                    view.setFrame(i);
                    write(QString("<section%1><img alt='Field' src='%2'><p>%3</p></section>")
                        .arg(i?QString(" hidden"):QString(),figureData(view,{1200,800}),stats(view).toHtmlEscaped()));
                }
                view.setFrame(saved);
                progress.setValue(frames);
                write(R"HTML(<script>
const frames=document.querySelectorAll("section"),button=document.querySelector("#play"),range=document.querySelector("#slider");
let i=0,timer;
function show(n){frames[i].hidden=true;i=n;frames[i].hidden=false;range.value=i;}
range.oninput=()=>show(Number(range.value));
button.onclick=()=>{if(timer){clearInterval(timer);timer=null;button.textContent="Play";}
else{timer=setInterval(()=>show((i+1)%frames.length),200);button.textContent="Pause";}};
</script>)HTML");
            } else if (kind=="report") {
                write(tr("<h2>Model study</h2><p>%1 points, %2 cells. Values use linear interpolation on the corner mesh.</p>")
                    .arg(view.mesh().points.size()).arg(view.mesh().cells.size()));
                for(auto* panel:{&view,ui->compare}) {
                    if(panel==ui->compare && panel->isHidden()) continue;
                    write("<img alt='Model view' src='"+figureData(*panel,{1800,1200})+"'><p>"+stats(*panel).toHtmlEscaped()+"</p>");
                }
                write("<h2>Study log</h2><pre>"+ui->messages->toPlainText().toHtmlEscaped()
                    +"</pre><h2>Studio source</h2><pre>"+script().toHtmlEscaped()+"</pre>");
            } else throw std::invalid_argument("Unknown export.");
            write("</html>");
        }
        if (!file.commit()) throw std::runtime_error(file.errorString().toStdString());
        ui->note(tr("Saved %1").arg(path));
        return true;
    }catch(const std::exception& e){
        view.setFrame(saved);
        ui->note(QString::fromUtf8(e.what()),true);
        return false;
    }
}
} // namespace penta::ide
