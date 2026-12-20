#pragma once
#include <QDialog>
#include <memory>

namespace penta {
class ExecutionCoordinator;
struct SourceSnapshot;
namespace ide {
// Owned by the active Studio window. A draft is sent to a new source buffer
// only on explicit acceptance. Opening a model never runs it.
class ModelBuilder final : public QDialog {
    Q_OBJECT
public:
    explicit ModelBuilder(ExecutionCoordinator&,QString folder,QWidget* parent=nullptr);
    ~ModelBuilder() override;
    bool readSource(const QString&);
    bool readDocument(const SourceSnapshot&);
    QString script() const;
    // Non-interactive document API. File menu actions handle confirmation.
    bool openModel(const QString& file);
    bool saveModel(const QString& file,bool includeResults=true);
    bool revertModel();
    QString modelPath() const;
    QString statusMessage() const;
    bool exportResult(const QString& path,const QString& kind);
    void reject() override;
private:
    struct Ui;
    std::unique_ptr<Ui> ui;
};
}
}
