// Presentation adapted from GTG Cell Studio's HelpMathBrowser.
#pragma once
#include "copilot_knowledge.hpp"
#include <QTextBrowser>
#include <QFont>
#include <QHash>
#include <QImage>
class QTimer;
namespace penta::assistant {
class HelpArticleBrowser final:public QTextBrowser {
public:
    explicit HelpArticleBrowser(QWidget* parent=nullptr);
    void showReference(const CopilotReference&,const QList<CopilotReference>& catalogue);
protected:
    QVariant loadResource(int,const QUrl&)override;
    QMimeData* createMimeDataFromSelection()const override;
    void resizeEvent(QResizeEvent*)override;
private:
    struct MathImage {
        QImage image;
        QString source;
        QFont inlineFont;
        bool display;
    };
    void render(bool preserveView);
    void alignInlineMath();
    QString inlineHtml(const QString&);
    QString bodyHtml(const QString&);
    QString mathHtml(const QString&,bool display=false);
    CopilotReference m_reference;
    QList<CopilotReference> m_catalogue;
    QHash<QString,MathImage> m_images;
    QTimer* m_resize=nullptr;
    qint64 m_imageBytes=0;
};
}
