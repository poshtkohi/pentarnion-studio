#pragma once
#include "ide/assistant/copilot_knowledge.hpp"
#include <QDialog>
#include <QHash>
#include <atomic>
class QLineEdit;
class QListWidget;
class QTextBrowser;
class QAction;
class QLabel;
class QComboBox;
class QTimer;
class QTabWidget;
class QTreeWidget;
class QTreeWidgetItem;
namespace penta::assistant {
class HelpArticleBrowser;
struct HelpSearchResult {CopilotReference reference;QString snippet;int score=0;};
// Pure, bounded file indexing; call on a worker. Only local documentation/source
// text is read. It never executes examples, loads modules or opens URLs.
QList<CopilotReference> loadDocumentationReferences(const QString& root,
                                                   const std::atomic_bool* cancel=nullptr);
void installDocumentationReferences(QList<CopilotReference> references);
class HelpDialog final:public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(QWidget* parent=nullptr);
    static QList<CopilotReference> allReferences();
    static QList<HelpSearchResult> searchReferences(const QString& query,int maximum=32);
    void search(const QString& query);
    void openTopic(const QString& id);
    void refreshIndex();
    void openLanguageReference(){openTopic(QStringLiteral("PENTA-language"));}
    QString currentTopicId()const{return currentTopic_;}
signals:
    void worksheetExampleRequested(const QString& relativePath);
private:
    void populate(const QString&);
    void populateContents();
    void populateExamples(const QList<CopilotReference>&);
    void setSearchView(bool results);
    void display(const QString& id,bool remember=true);
    void navigate(int delta);
    QLineEdit* query_;
    QListWidget* topics_;
    QTabWidget* sidebar_;
    QTreeWidget* contents_;
    QTreeWidgetItem* exampleRoot_;
    QStringList exampleTopicIds_;
    QHash<QString,QTreeWidgetItem*> contentsById_;
    HelpArticleBrowser* article_;
    QLabel *summary_,*provenance_;
    QComboBox* category_;
    QTimer* searchTimer_;
    QAction *back_,*forward_;
    QStringList history_;
    int historyIndex_=-1;
    QString currentTopic_;
};
}
