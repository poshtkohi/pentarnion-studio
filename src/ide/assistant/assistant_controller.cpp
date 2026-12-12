// Host adapter around GTG's Copilot presentation/provider components. All
// Pentarnion edits cross the host's explicit source-snapshot apply boundary.
#include "ide/assistant/assistant_controller.hpp"
#include "ide/assistant/copilot_panel.hpp"
#include "ide/assistant/copilot_settings.hpp"
#include "ide/assistant/help_navigation.hpp"
#include "ide/assistant/help_search.hpp"
#include "ide/assistant/offline_help.hpp"
#include "ide/syntax_highlighter.hpp"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QScopedValueRollback>
#include <QStringDecoder>
#include <QSplitter>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
namespace penta::assistant {
namespace {
constexpr qsizetype MaximumContextCharacters=64*1024;
QString providerName(CloudProvider provider){
    switch(provider){
    case CloudProvider::OpenAI:return QStringLiteral("OpenAI");
    case CloudProvider::AzureOpenAI:return QStringLiteral("Azure OpenAI");
    case CloudProvider::Gemini:return QStringLiteral("Google Gemini");
    case CloudProvider::Anthropic:return QStringLiteral("Anthropic (Claude)");
    }
    return {};
}
SourceSnapshot safeSnapshot(const AssistantController::SourceProvider& source){return source?source():SourceSnapshot{};}
QString contextTitle(CopilotPanel::ContextMode mode,bool worksheet){
    switch(mode){
    case CopilotPanel::ContextMode::None:return QStringLiteral("No source shared");
    case CopilotPanel::ContextMode::Selection:return worksheet?QStringLiteral("Selected worksheet code"):QStringLiteral("Selected source text");
    case CopilotPanel::ContextMode::CurrentSource:return worksheet?QStringLiteral("Current worksheet group"):QStringLiteral("Current source document");
    }
    return {};
}
void appendReferences(QList<CopilotSharedContext>& contexts,const QList<CopilotReference>& references){
    for(const auto& ref:references)
        contexts.append({ref.id,ref.title+QStringLiteral(" — ")+ref.location,ref.text});
}
QString worksheetAlgebra(const QString& algebraId,double gamma,const QString& languageVersion){
    return QStringLiteral("Algebra setting %1\nGamma %2\nStudio language %3")
        .arg(algebraId,QString::number(gamma,'g',17),languageVersion);
}
}
assistant_detail::TextTurn assistant_detail::prepareTextTurn(const CloudCopilotConfig& config,const QList<CloudChatMessage>& history,const QString& newUserTurn,const QString& previousResponse){
    TextTurn result;const bool stored=config.rememberConversation&&cloudSupportsStoredConversation(config.provider);
    result.options.previousResponseId=stored?previousResponse:QString();
    result.messages=result.options.previousResponseId.isEmpty()?history:QList<CloudChatMessage>{};result.messages.append({QStringLiteral("user"),newUserTurn});
    if(stored&&result.options.previousResponseId.isEmpty())result.options.initialReference=copilot_knowledge::coreReference();
    result.options.cacheKey=QStringLiteral("pentarnion_studio_0_2");result.instructions=copilotResponsePolicy()+QStringLiteral("\n\n")+copilot_knowledge::coreReference();return result;
}
AssistantController::AssistantController(QMainWindow* window,SourceProvider source,ApplyCallback apply,QString root,bool persistence)
    :QObject(window),window_(window),source_(std::move(source)),apply_(std::move(apply)),documentationRoot_(std::move(root)),persistence_(persistence){
    dock_=new QDockWidget(QStringLiteral("Copilot"),window);dock_->setObjectName(QStringLiteral("copilotDock"));dock_->setAllowedAreas(Qt::LeftDockWidgetArea|Qt::RightDockWidgetArea);panel_=new CopilotPanel(dock_);dock_->setWidget(panel_);window->addDockWidget(Qt::RightDockWidgetArea,dock_);dock_->hide();
    dock_->toggleViewAction()->setObjectName(QStringLiteral("viewCopilot"));
    if(persistence_){QString ignored;config_=CopilotSettingsDialog::loadConfiguration(&ignored);}
    panel_->setConfigured(validateCopilotSettings(config_),connectionName());
    connect(dock_,&QDockWidget::visibilityChanged,this,[this](bool visible){if(visible)ensureDocumentation();});
    connect(panel_,&CopilotPanel::sendRequested,this,&AssistantController::send);
    connect(panel_,&CopilotPanel::stopRequested,this,&AssistantController::stop);
    connect(panel_,&CopilotPanel::settingsRequested,this,&AssistantController::configure);
    connect(panel_,&CopilotPanel::newChatRequested,this,[this]{newChat();});
    connect(panel_,&CopilotPanel::contextPreviewRequested,this,&AssistantController::previewContext);
    connect(panel_,&CopilotPanel::codeReviewRequested,this,[this](const QString& text){reviewCode(text,false);});
    connect(panel_,&CopilotPanel::codeInsertRequested,this,[this](const QString& text){reviewCode(text,true);});
    connect(panel_,&CopilotPanel::referenceRequested,this,[this](const QString& id){ensureHelp()->openTopic(id);});
    connect(panel_,&CopilotPanel::fileAttachmentsRequested,this,&AssistantController::attachFiles);
    connect(panel_,&CopilotPanel::contextAttachmentsRequested,this,&AssistantController::manageAttachments);
    connect(panel_,&CopilotPanel::contextChanged,this,[this]{panel_->setContextDescription(contextTitle(panel_->contextMode(),worksheetContext_));});
    panel_->setContextDescription(contextTitle(panel_->contextMode(),worksheetContext_));
}
AssistantController::~AssistantController(){shutdown();}
QAction* AssistantController::toggleAction()const{return dock_->toggleViewAction();}
QString AssistantController::connectionName()const{return config_.model.isEmpty()?QString():providerName(config_.provider)+QStringLiteral(" · ")+config_.model;}
bool AssistantController::setConfiguration(const CloudCopilotConfig& configuration,QString* error){
    if(!validateCopilotSettings(configuration,error))return false;
    // As in GTG, a new connection starts at the local welcome. Keep an unsent
    // question, while retiring prior responses and queued provider callbacks.
    newChat(true);config_.apiKey.fill('\0');config_=configuration;
    panel_->setConfigured(true,connectionName());return true;
}
void AssistantController::configure(){
    CopilotSettingsDialog dialog(window_);dialog.setConfiguration(config_);if(persistence_)dialog.setRememberKey(CopilotSettingsDialog::rememberedKey());
    if(!persistence_){if(auto* remember=dialog.findChild<QCheckBox*>(QStringLiteral("copilotRememberKey"))){remember->setChecked(false);remember->setEnabled(false);}}
    if(dialog.exec()!=QDialog::Accepted)return;
    const auto candidate=dialog.configuration();
    QString error;
    if(!validateCopilotSettings(candidate,&error)){panel_->appendNotice(error);return;}
    if(persistence_&&!CopilotSettingsDialog::saveConfiguration(candidate,dialog.rememberKey(),&error)){panel_->appendNotice(error);return;}
    setConfiguration(candidate,&error);
}
void AssistantController::ensureDocumentation(){
    if(stopped_||documentationLoaded_||documentationWorker_.joinable())return;
    documentationCancel_=std::make_shared<std::atomic_bool>(false);const auto cancelled=documentationCancel_;const auto root=documentationRoot_;
    documentationWorker_=std::jthread([this,cancelled,root]{
        auto references=loadDocumentationReferences(root,cancelled.get());if(cancelled->load())return;
        // shutdown joins this member before QObject destruction; the context
        // discards delivery if the owner is subsequently destroyed.
        QMetaObject::invokeMethod(this,[this,references=std::move(references)]()mutable{if(stopped_)return;installDocumentationReferences(std::move(references));documentationLoaded_=true;if(help_)help_->refreshIndex();},Qt::QueuedConnection);
    });
}
HelpDialog* AssistantController::ensureHelp(){
    ensureDocumentation();
    if(!help_){
        help_=new HelpDialog(window_);
        connect(help_,&HelpDialog::worksheetExampleRequested,this,[this](const QString& relative){
            if(!openWorksheetExample_||documentationRoot_.isEmpty()||!relative.startsWith(QStringLiteral("examples/"))||
                QDir::cleanPath(relative)!=relative||!relative.endsWith(QStringLiteral(".pw")))return;
            const auto root=QDir(QDir(documentationRoot_).filePath(QStringLiteral("examples"))).canonicalPath();
            const QFileInfo sample(QDir(documentationRoot_).filePath(relative));
            const auto canonical=sample.canonicalFilePath();
            if(!root.isEmpty()&&sample.isFile()&&canonical.startsWith(root+QLatin1Char('/'))&&
                openWorksheetExample_(canonical)&&help_)help_->hide();
        });
    }
    return help_;
}
void AssistantController::setWorksheetExampleOpener(std::function<bool(const QString&)> callback){
    openWorksheetExample_=std::move(callback);
}
HelpSearchBox* AssistantController::createHelpSearch(QWidget* parent){
    auto* search=new HelpSearchBox(parent);search->searchRequested=[this](const QString& text){showHelp(text);};
    search->topicRequested=[this](const QString& id){ensureHelp()->openTopic(id);};return search;
}
void AssistantController::showHelp(const QString& query){
    if(stopped_)return;
    ensureHelp();
    if(query==QStringLiteral("language-reference")||query==QStringLiteral("PENTA-language"))help_->openLanguageReference();
    else if(query==QStringLiteral("PENTA-symbolic"))help_->openTopic(query);
    else if(query.trimmed().isEmpty())help_->openTopic(QStringLiteral("PENTA-home"));
    else help_->search(query);
}
void AssistantController::contextHelp(const QString& term){
    if(stopped_)return;
    const auto selection=term.trimmed();
    if(const auto topic=nativeWorkflowKeyword(selection);!topic.isEmpty())ensureHelp()->openTopic(topic);
    else if(const auto topic=objectProgrammingKeyword(selection);!topic.isEmpty())ensureHelp()->openTopic(topic);
    else if(const auto topic=coreUtilityKeyword(selection);!topic.isEmpty())ensureHelp()->openTopic(topic);
    else showHelp(selection);
}
void AssistantController::setWorksheetContext(bool worksheet){
    if(worksheetContext_==worksheet)return;
    worksheetContext_=worksheet;
    panel_->setWorksheetContext(worksheet);
    panel_->setContextDescription(contextTitle(panel_->contextMode(),worksheetContext_));
}
void AssistantController::setScienceBusy(bool busy){scienceBusy_=busy;panel_->setScienceBusy(busy);if(busy&&reviewDialog_)if(auto* apply=reviewDialog_->findChild<QPushButton*>(QStringLiteral("copilotApplyProposal")))apply->setEnabled(false);}
void AssistantController::invalidateSource(){
    if(stopped_)return;
    // Routine typing, cursor changes and autosaves are not conversation events.
    // Retire a live answer/review once, rather than append a notice per edit.
    if(sourceProposalLive_){
        sourceProposalLive_=false;
        panel_->invalidateProposals(applyingProposal_?QString():QStringLiteral("Source changed; review and validate a new proposal."));
    }
    if(reviewDialog_)if(auto* apply=reviewDialog_->findChild<QPushButton*>(QStringLiteral("copilotApplyProposal")))apply->setEnabled(false);
}
QList<CopilotReference> AssistantController::referencesFor(const QString& prompt,const QString& symbolicContext)const{
    if(!panel_->includeReference())return {};
    return copilot_knowledge::retrieve(prompt,symbolicContext,5,18000);
}
QList<CopilotSharedContext> AssistantController::selectedContexts(
    const SourceSnapshot& snapshot,const QList<CopilotReference>& references)const{
    QList<CopilotSharedContext> contexts;
    const auto mode=panel_->contextMode();
    if(mode!=CopilotPanel::ContextMode::None&&snapshot.valid()){
        const auto content=mode==CopilotPanel::ContextMode::Selection?snapshot.selection:snapshot.text;
        if(!content.isEmpty()){
            auto name=QFileInfo(snapshot.path).fileName();
            if(snapshot.worksheetGroup){
                if(name.isEmpty())name=QStringLiteral("Untitled worksheet");
                contexts.append({QStringLiteral("worksheet-group"),name+QStringLiteral(" — ")+contextTitle(mode,true),content});
                contexts.append({QStringLiteral("worksheet-settings"),QStringLiteral("Worksheet settings"),
                                 worksheetAlgebra(snapshot.algebraId,snapshot.gamma,snapshot.languageVersion)});
            }else{
                if(name.isEmpty())name=QStringLiteral("Unsaved .p source");
                contexts.append({QStringLiteral("source"),name,content});
            }
        }
    }
    contexts.append(attachments_);
    appendReferences(contexts,references);
    return contexts;
}
void AssistantController::ensureClient(){
    if(client_)return;
    client_=new CloudCopilotClient(this);
    connect(client_,&CloudCopilotClient::textDelta,this,[this](quint64 request,const QString& text){if(stopped_||request!=request_)return;response_+=text;panel_->appendAssistantDelta(text);});
    connect(client_,&CloudCopilotClient::responseMetadata,this,[this](quint64 request,const CloudResponseMetadata& metadata){if(stopped_||request!=request_)return;usage_=metadata.usage;pendingResponse_=metadata.responseId;});
    connect(client_,&CloudCopilotClient::completed,this,[this](quint64 request,const QString& text){
        if(stopped_||request!=request_)return;
        response_=text;
        ledger_.commit(pendingTurn_);
        history_.append({QStringLiteral("user"),pendingUser_});
        history_.append({QStringLiteral("assistant"),text});
        const bool stored=config_.rememberConversation&&cloudSupportsStoredConversation(config_.provider);
        previousResponse_=stored?pendingResponse_:QString();
        panel_->setReferences(references_);panel_->finishAssistant();panel_->setBusy(false);panel_->setFollowupPrompts(copilot_knowledge::suggestedFollowups(pendingUser_,references_));panel_->setUsageSummary(cloudUsageSummary(usage_,config_.prices));
        if(!sourceSnapshotMatches(responseSnapshot_,safeSnapshot(source_))){
            panel_->invalidateProposals(sourceProposalLive_?QStringLiteral("Source changed during the response; this proposal cannot be applied."):QString());
            sourceProposalLive_=false;
        }
    });
    connect(client_,&CloudCopilotClient::failed,this,[this](quint64 request,const QString& error){if(stopped_||request!=request_)return;sourceProposalLive_=false;panel_->finishAssistant(error);panel_->setBusy(false);panel_->setUsageSummary(QStringLiteral("Request failed; no usage estimate available."));});
    connect(client_,&CloudCopilotClient::cancelled,this,[this](quint64 request){if(stopped_||request!=request_)return;sourceProposalLive_=false;panel_->finishAssistant(QStringLiteral("Response cancelled."));panel_->setBusy(false);});
}
void AssistantController::send(const QString& prompt){
    if(stopped_||scienceBusy_||(client_&&client_->active()))return;
    if(prompt.trimmed().isEmpty()||prompt.size()>CopilotPanel::MaximumPromptCharacters)return;
    ensureDocumentation();
    const auto snapshot=safeSnapshot(source_);
    const auto mode=panel_->contextMode();
    const auto context=mode==CopilotPanel::ContextMode::Selection?snapshot.selection:snapshot.text;
    if(mode!=CopilotPanel::ContextMode::None&&context.size()>MaximumContextCharacters){
        panel_->appendNotice(QStringLiteral("Selected source exceeds 64 KiB. Select a smaller relevant section or choose Context: None."));
        return;
    }
    const bool shareWorksheet=snapshot.worksheetGroup&&mode!=CopilotPanel::ContextMode::None;
    if(shareWorksheet&&context.trimmed().isEmpty()){
        panel_->appendNotice(QStringLiteral("Select worksheet code, place the caret in a group, or choose Context: None."));
        return;
    }
    const auto references=referencesFor(prompt,shareWorksheet?context:QString());
    const auto contexts=selectedContexts(snapshot,references);
    if(shareWorksheet){
        showContextPreview(QStringLiteral("Send worksheet context"),contextTitle(mode,true),
                            prompt,contexts,[this,prompt,snapshot,mode,contexts,references]{
            const auto current=safeSnapshot(source_);
            if(!sourceSnapshotMatches(snapshot,current)||(mode==CopilotPanel::ContextMode::Selection&&snapshot.selection!=current.selection)){
                panel_->appendNotice(QStringLiteral("The worksheet group changed. Preview the current group before sending."));
                return;
            }
            sendPrepared(prompt,snapshot,contexts,references);
        });
        return;
    }
    sendPrepared(prompt,snapshot,contexts,references);
}
void AssistantController::sendPrepared(const QString& prompt,const SourceSnapshot& snapshot,
                                        const QList<CopilotSharedContext>& contexts,
                                        const QList<CopilotReference>& references){
    if(stopped_||scienceBusy_||(client_&&client_->active()))return;
    QString error;
    if(!validateCopilotSettings(config_,&error)){
        panel_->appendNotice(error);
        return;
    }
    qsizetype retained=0;for(const auto& message:history_)retained+=message.text.size();
    if(history_.size()>30||retained>192*1024){history_.clear();ledger_.clear();previousResponse_.clear();panel_->appendNotice(QStringLiteral("Cloud context limit reached; a new bounded provider conversation starts with the currently selected context."));}
    pendingTurn_=ledger_.prepare(prompt,contexts);
    if(pendingTurn_.text.size()>256*1024){
        panel_->appendNotice(QStringLiteral("Message and context exceed 256 KiB. Remove attachments or select less source."));
        return;
    }
    responseSnapshot_=snapshot;
    sourceProposalLive_=snapshot.valid()&&!snapshot.worksheetGroup;
    pendingUser_=pendingTurn_.text;response_.clear();pendingResponse_.clear();usage_={};references_=references;
    panel_->appendUser(prompt,panel_->draftPrompt()==prompt);panel_->beginAssistant();
    if(!sourceProposalLive_)panel_->invalidateProposals();
    panel_->setBusy(true);panel_->setUsageSummary(QStringLiteral("Waiting for provider usage…"));
    const auto turn=assistant_detail::prepareTextTurn(config_,history_,pendingUser_,previousResponse_);
    ensureClient();client_->send(++request_,config_,turn.instructions,turn.messages,turn.options);
}
void AssistantController::stop(){if(client_&&client_->active())client_->cancel();}
void AssistantController::newChat(bool preserveDraft){stop();++request_;if(reviewDialog_)reviewDialog_->reject();if(contextDialog_)contextDialog_->reject();sourceProposalLive_=false;history_.clear();ledger_.clear();previousResponse_.clear();response_.clear();responseSnapshot_={};panel_->clearConversation(preserveDraft);panel_->setBusy(false);}
void AssistantController::previewContext(){
    const auto snapshot=safeSnapshot(source_);
    const auto mode=panel_->contextMode();
    const auto prompt=panel_->draftPrompt();
    const auto context=snapshot.worksheetGroup&&mode!=CopilotPanel::ContextMode::None?
        (mode==CopilotPanel::ContextMode::Selection?snapshot.selection:snapshot.text):QString();
    const auto references=referencesFor(prompt,context.left(MaximumContextCharacters));
    showContextPreview(QStringLiteral("Outgoing context preview"),contextTitle(mode,snapshot.worksheetGroup),
                       prompt,selectedContexts(snapshot,references));
}
void AssistantController::explainWorksheetResult(const QString& worksheetName,const QString& groupText,
    const QString& algebraId,double gamma,const QString& languageVersion,const QString& text,
    const QString& latex,const QString& algebraDeclarations){
    if(stopped_||scienceBusy_||(client_&&client_->active())||(text.isEmpty()&&latex.isEmpty()))return;
    dock_->show();dock_->raise();ensureDocumentation();
    if(groupText.size()+text.size()+latex.size()+algebraDeclarations.size()>MaximumContextCharacters){
        panel_->appendNotice(QStringLiteral("This worksheet result and its source exceed the 64 KiB context limit."));
        return;
    }
    const auto name=worksheetName.isEmpty()?QStringLiteral("Untitled worksheet"):QFileInfo(worksheetName).fileName();
    const auto prompt=QStringLiteral("Explain this symbolic worksheet result. Explain how it follows from the supplied code and algebra, including any domain conditions or ordering that matter.");
    QList<CopilotSharedContext> contexts{
        {QStringLiteral("worksheet-result"),name+QStringLiteral(" — selected result"),
         text+(latex.isEmpty()?QString():QStringLiteral("\n\nLaTeX\n")+latex)},
        {QStringLiteral("worksheet-result-source"),QStringLiteral("Producing group"),groupText},
        {QStringLiteral("worksheet-result-algebra"),QStringLiteral("Algebra context"),
         worksheetAlgebra(algebraId,gamma,languageVersion)+(algebraDeclarations.isEmpty()?QString():
                         QStringLiteral("\n\nExplicit declarations\n")+algebraDeclarations)}
    };
    const auto references=referencesFor(prompt,QStringLiteral("symbolic\n")+groupText);
    appendReferences(contexts,references);
    SourceSnapshot snapshot;snapshot.worksheetGroup=true;
    showContextPreview(QStringLiteral("Explain this worksheet result"),name,
                        prompt,contexts,[this,prompt,snapshot,contexts,references]{
        sendPrepared(prompt,snapshot,contexts,references);
    });
}
void AssistantController::showContextPreview(const QString& title,const QString& description,
    const QString& prompt,const QList<CopilotSharedContext>& contexts,std::function<void()> approve){
    if(contextDialog_)contextDialog_->reject();
    auto* dialog=new QDialog(window_);contextDialog_=dialog;
    dialog->setObjectName(QStringLiteral("copilotContextPreviewDialog"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);dialog->resize(760,570);
    auto* layout=new QVBoxLayout(dialog);
    auto* preview=new QPlainTextEdit(dialog);
    preview->setObjectName(QStringLiteral("copilotOutgoingContext"));
    preview->setReadOnly(true);
    auto contents=description+QStringLiteral("\nProvider: ")+connectionName()+
        QStringLiteral("\nReview the new context for this turn. Opening this preview sends nothing.");
    if(!prompt.isEmpty())contents+=QStringLiteral("\n\nQuestion\n")+prompt;
    for(const auto& context:contexts)contents+=QStringLiteral("\n\n")+context.title+QLatin1Char('\n')+context.text;
    preview->setPlainText(contents);
    layout->addWidget(preview,1);
    if(approve){
        auto* controls=new QDialogButtonBox(QDialogButtonBox::Cancel,dialog);
        auto* send=controls->addButton(QStringLiteral("Send to Copilot"),QDialogButtonBox::AcceptRole);
        send->setObjectName(QStringLiteral("copilotConfirmContextSend"));
        send->setAutoDefault(false);send->setDefault(false);
        const bool configured=validateCopilotSettings(config_);
        send->setEnabled(configured);
        if(!configured){
            auto* notice=new QLabel(QStringLiteral("Connect a provider in Copilot settings to send this request."),dialog);
            notice->setWordWrap(true);layout->addWidget(notice);
        }
        connect(controls,&QDialogButtonBox::accepted,this,[dialog,approve=std::move(approve)]{
            dialog->accept();approve();
        });
        connect(controls,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
        layout->addWidget(controls);
        dialog->open();
    }else{
        auto* controls=new QDialogButtonBox(QDialogButtonBox::Close,dialog);
        connect(controls,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
        layout->addWidget(controls);dialog->show();
    }
}
void AssistantController::attachFiles(){
    const auto paths=QFileDialog::getOpenFileNames(window_,QStringLiteral("Attach local context"),{},QStringLiteral("Text context (*.p *.txt *.md *.log *.json *.csv *.tsv)"));
    const QSet<QString> extensions={QStringLiteral("p"),QStringLiteral("txt"),QStringLiteral("md"),QStringLiteral("log"),QStringLiteral("json"),QStringLiteral("csv"),QStringLiteral("tsv")};
    for(const auto& path:paths){
        if(attachments_.size()>=4){panel_->appendNotice(QStringLiteral("At most four context attachments can be selected."));break;}
        const QFileInfo info(path);if(!info.isFile()||info.isSymLink()||!extensions.contains(info.suffix().toLower())||info.size()>64*1024){panel_->appendNotice(QStringLiteral("Choose a text context file of at most 64 KiB."));continue;}
        QFile file(path);if(!file.open(QIODevice::ReadOnly))continue;const auto bytes=file.read(64*1024+1);QStringDecoder decoder(QStringDecoder::Utf8);const auto text=decoder.decode(bytes);if(bytes.size()>64*1024||bytes.contains('\0')||decoder.hasError()){panel_->appendNotice(QStringLiteral("Attachment is not bounded valid UTF-8 text."));continue;}
        const auto id=QStringLiteral("attachment:")+info.canonicalFilePath();bool duplicate=false;for(auto& attachment:attachments_)if(attachment.id==id){attachment.text=text;duplicate=true;break;}if(!duplicate)attachments_.append({id,info.fileName(),text});
    }
    panel_->setAttachmentSummary(QStringLiteral("%1 file(s)").arg(attachments_.size()));
}
void AssistantController::manageAttachments(){
    auto* dialog=new QDialog(window_);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowTitle(QStringLiteral("Selected context attachments"));dialog->resize(650,420);auto* layout=new QVBoxLayout(dialog);auto* list=new QListWidget(dialog);for(const auto& attachment:attachments_){auto* item=new QListWidgetItem(attachment.title,list);item->setData(Qt::UserRole,attachment.id);item->setToolTip(attachment.text.left(4096));}layout->addWidget(list);auto* remove=new QPushButton(QStringLiteral("Remove selected"),dialog);layout->addWidget(remove);connect(remove,&QPushButton::clicked,dialog,[this,list]{const auto selected=list->selectedItems();for(auto* item:selected){const auto id=item->data(Qt::UserRole).toString();for(int index=attachments_.size()-1;index>=0;--index)if(attachments_[index].id==id)attachments_.removeAt(index);delete item;}panel_->setAttachmentSummary(QStringLiteral("%1 file(s)").arg(attachments_.size()));});auto* close=new QDialogButtonBox(QDialogButtonBox::Close,dialog);connect(close,&QDialogButtonBox::rejected,dialog,&QDialog::reject);layout->addWidget(close);dialog->show();
}
void AssistantController::reviewCode(const QString& source,bool insert){
    reviewSuggestion(responseSnapshot_,source,insert);
}
void AssistantController::reviewSuggestion(const SourceSnapshot& snapshot,const QString& source,bool insert){
    if(stopped_||scienceBusy_||validationRunning_||!apply_)return;
    if(snapshot.worksheetGroup){panel_->appendNotice(QStringLiteral("Copy a suggestion into the worksheet group to edit it."));return;}
    if(!sourceSnapshotMatches(snapshot,safeSnapshot(source_))){panel_->appendNotice(QStringLiteral("This suggestion does not match the current source snapshot. Ask again with the current source selected."));return;}
    if(reviewDialog_){reviewDialog_->raise();return;}
    sourceProposalLive_=true;
    auto* dialog=new QDialog(window_);reviewDialog_=dialog;dialog->setObjectName(QStringLiteral("copilotSourceReview"));dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setWindowTitle(QStringLiteral("Review Pentarnion source changes"));dialog->resize(1100,720);
    auto* layout=new QVBoxLayout(dialog);auto* mode=new QComboBox(dialog);mode->setObjectName(QStringLiteral("copilotProposalTarget"));mode->addItem(QStringLiteral("Replace entire source document"));mode->addItem(snapshot.selectionStart!=snapshot.selectionEnd?QStringLiteral("Replace captured selection"):QStringLiteral("Insert at captured cursor"));mode->setCurrentIndex(insert?1:0);layout->addWidget(mode);
    auto* split=new QSplitter(dialog);auto* before=new QPlainTextEdit(split);before->setReadOnly(true);before->setPlainText(snapshot.text);auto* after=new QPlainTextEdit(split);after->setObjectName(QStringLiteral("copilotCandidateSource"));auto* beforeSyntax=new penta::SyntaxHighlighter(before->document());auto* afterSyntax=new penta::SyntaxHighlighter(after->document());Q_UNUSED(beforeSyntax);Q_UNUSED(afterSyntax);layout->addWidget(split,1);
    auto* status=new QLabel(QStringLiteral("Review the complete proposed source. Validation never executes it."),dialog);status->setObjectName(QStringLiteral("copilotValidationStatus"));status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addWidget(status);
    auto* controls=new QDialogButtonBox(QDialogButtonBox::Cancel,dialog);auto* validate=controls->addButton(QStringLiteral("Validate"),QDialogButtonBox::ActionRole);validate->setObjectName(QStringLiteral("copilotValidateProposal"));auto* apply=controls->addButton(QStringLiteral("Apply"),QDialogButtonBox::AcceptRole);apply->setObjectName(QStringLiteral("copilotApplyProposal"));apply->setEnabled(false);layout->addWidget(controls);
    const auto state=std::make_shared<SourceValidation>();const auto makeCandidate=[snapshot,source,mode]{if(mode->currentIndex()==0)return source;auto text=snapshot.text;const int begin=std::clamp(snapshot.selectionStart,0,int(text.size())),end=std::clamp(snapshot.selectionEnd,begin,int(text.size()));text.replace(begin,end-begin,source);return text;};after->setPlainText(makeCandidate());
    connect(mode,qOverload<int>(&QComboBox::currentIndexChanged),dialog,[after,makeCandidate]{after->setPlainText(makeCandidate());});connect(after,&QPlainTextEdit::textChanged,dialog,[apply,status,state]{state->valid=false;apply->setEnabled(false);status->setText(QStringLiteral("Proposal edited; validate again before Apply."));});
    connect(controls,&QDialogButtonBox::rejected,dialog,&QDialog::reject);
    connect(dialog,&QDialog::finished,this,[this]{if(validationCancel_)validationCancel_->store(true);});
    connect(validate,&QPushButton::clicked,dialog,[this,dialog=QPointer<QDialog>(dialog),snapshot,after,status,validate,apply,state]{
        if(validationRunning_||!dialog)return;
        if(!sourceSnapshotMatches(snapshot,safeSnapshot(source_))){
            status->setText(QStringLiteral("Source changed; close this review and request a new proposal."));
            return;
        }
        validationRunning_=true;validationCancel_=std::make_shared<std::atomic_bool>(false);const auto cancelled=validationCancel_;const auto candidate=after->toPlainText();validate->setEnabled(false);apply->setEnabled(false);after->setReadOnly(true);status->setText(QStringLiteral("Checking syntax, types, grouping and original import snapshots…"));
        validationWorker_=std::jthread([this,dialog,snapshot,candidate,cancelled,status,validate,apply,after,state]{auto result=validateSourceSuggestion(snapshot,candidate,cancelled);QMetaObject::invokeMethod(this,[this,dialog,snapshot,result=std::move(result),status,validate,apply,after,state]()mutable{validationRunning_=false;if(stopped_||!dialog)return;*state=std::move(result);after->setReadOnly(false);validate->setEnabled(true);const bool current=sourceSnapshotMatches(snapshot,safeSnapshot(source_)),sameCandidate=after->toPlainText()==state->candidate;status->setText(!current?QStringLiteral("Source changed while checking. This proposal cannot be applied."):!sameCandidate?QStringLiteral("Proposal changed while checking. Validate the current proposal again."):state->message);apply->setEnabled(current&&sameCandidate&&state->valid&&!scienceBusy_);},Qt::QueuedConnection);});
    });
    connect(apply,&QPushButton::clicked,dialog,[this,dialog=QPointer<QDialog>(dialog),snapshot,after,status,apply,validate,state]{
        QString error;if(!state->valid||scienceBusy_||after->toPlainText()!=state->candidate||!sourceSnapshotMatches(snapshot,safeSnapshot(source_))||!sourceDependenciesMatch(*state,false,&error)){apply->setEnabled(false);status->setText(error.isEmpty()?QStringLiteral("The source or proposal changed; validate again."):error);return;}
        // Rehash imported bytes away from the GUI thread immediately before
        // application. The GUI then rechecks source identity and metadata.
        validationRunning_=true;apply->setEnabled(false);validate->setEnabled(false);after->setReadOnly(true);status->setText(QStringLiteral("Rechecking imported source identities before Apply…"));
        validationCancel_=std::make_shared<std::atomic_bool>(false);const auto cancelled=validationCancel_;const auto accepted=*state;
        validationWorker_=std::jthread([this,dialog,snapshot,after,status,apply,validate,accepted,cancelled]{
            QString dependencyError;const bool matches=sourceDependenciesMatch(accepted,true,&dependencyError);
            QMetaObject::invokeMethod(this,[this,dialog,snapshot,after,status,apply,validate,accepted,cancelled,matches,dependencyError]{
                validationRunning_=false;if(stopped_||!dialog)return;after->setReadOnly(false);validate->setEnabled(true);
                QString error=dependencyError;
                if(cancelled->load()||!matches||scienceBusy_||after->toPlainText()!=accepted.candidate||!sourceSnapshotMatches(snapshot,safeSnapshot(source_))||!sourceDependenciesMatch(accepted,false,&error)){status->setText(error.isEmpty()?QStringLiteral("The source changed; validate again before Apply."):error);return;}
                QScopedValueRollback<bool> applying(applyingProposal_,true);
                if(!apply_(snapshot,accepted.candidate,&error)){status->setText(error.isEmpty()?QStringLiteral("The host rejected this stale source edit."):error);return;}
                sourceProposalLive_=false;
                panel_->invalidateProposals(QStringLiteral("Applied as an undoable source edit. Run remains explicit."));dialog->accept();
            },Qt::QueuedConnection);
        });
    });
    dialog->show();
}
void AssistantController::shutdown(){
    if(stopped_)return;
    stopped_=true;
    ++request_;
    if(client_)client_->cancel();
    if(documentationCancel_)documentationCancel_->store(true);
    if(validationCancel_)validationCancel_->store(true);
    if(documentationWorker_.joinable())documentationWorker_.join();
    if(validationWorker_.joinable())validationWorker_.join();
    if(reviewDialog_)reviewDialog_->close();
    if(contextDialog_)contextDialog_->close();
    if(help_)help_->close();
    config_.apiKey.fill('\0');
    config_.apiKey.clear();
}
}
