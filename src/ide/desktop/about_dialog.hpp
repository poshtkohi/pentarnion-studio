#pragma once
#include <QDialog>
#include <QStringList>
#include <functional>

class QScreen;

namespace penta::desktop {
struct AboutOptions {
    QString version;
    QStringList licenseRoots;
    QString referenceRoot;
    std::function<bool()> calculationPending;
    QScreen* screen = nullptr;
};
QString studioCopyrightText(int year = 0);

// Application information, feature references and native module inventory.
class AboutDialog final : public QDialog {
public:
    explicit AboutDialog(QWidget* parent = nullptr, const AboutOptions& options = {});

protected:
    void changeEvent(QEvent* event) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
#endif
};
}
