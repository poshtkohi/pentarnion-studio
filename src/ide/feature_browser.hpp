#pragma once
#include <QWidget>
#include <functional>
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTreeWidget;
namespace penta {
class FeatureRulesPage final : public QWidget {
    Q_OBJECT
public:
    explicit FeatureRulesPage(const QString& referenceRoot, QWidget* parent = nullptr);
    int ruleCount() const;

private:
    void loadRules();
    void showRule();

    QString root_;
    QTreeWidget* rules_;
    QPlainTextEdit* text_;
    QLineEdit* filter_;
    QLabel* version_;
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
};
}
