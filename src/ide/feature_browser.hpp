#pragma once
#include <QWidget>
#include <functional>
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTreeWidget;
namespace penta {
class FeatureRulesPage final : public QWidget {
    Q_OBJECT
public:
    explicit FeatureRulesPage(const QString& referenceRoot, QWidget* parent = nullptr);
    void ensureRulesLoaded();
    int ruleCount() const;

private:
    void loadRules();
    void showRule();
    void applyFilter();

    QString root_;
    QTreeWidget* rules_;
    QPlainTextEdit* text_;
    QLineEdit* filter_;
    QLabel* version_;
    QPushButton* reload_;
    bool rulesRequested_ = false;
};

class NativeModulesPage final : public QWidget {
    Q_OBJECT
public:
    explicit NativeModulesPage(std::function<bool()> busy = {}, QWidget* parent = nullptr);
    void refreshModules();

private:
    void loadSelectedModule();

    std::function<bool()> busy_;
    QTreeWidget* modules_;
    QLabel* moduleStatus_;
    QPushButton* refresh_;
    QPushButton* load_;
    bool refreshing_ = false;
};
}
