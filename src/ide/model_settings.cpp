#include "model_settings.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace penta::ide {
namespace b = mp::builder;
namespace {
QString text(const std::string& s) { return QString::fromStdString(s); }

QLabel* paragraph(const QString& value, QWidget* parent, bool heading=false) {
    auto* label=new QLabel(value,parent);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    if (heading) {
        QFont font=label->font();
        font.setBold(true);
        label->setFont(font);
    }
    return label;
}
QFormLayout* fieldLayout(QVBoxLayout* layout) {
    auto* rows=new QFormLayout;
    rows->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    rows->setRowWrapPolicy(QFormLayout::WrapLongRows);
    rows->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    layout->addLayout(rows);
    return rows;
}
const b::Property* findProperty(const std::vector<b::Property>& list, const std::string& key) {
    for (const auto& item : list) if (item.key==key) return &item;
    return nullptr;
}
} // namespace

// Editors hold literal Studio expressions. Neither constructing the panel
// nor changing a value invokes the interpreter or opens a file.
struct ModelSettings::Form {
    ModelSettings* owner;
    QScrollArea* scroll;
    QPushButton* apply;
    QPushButton* revert;
    QLabel* equation=nullptr;
    QLabel* feedback=nullptr;
    QPushButton* defaults=nullptr;
    QLineEdit* name=nullptr;
    QComboBox* type=nullptr;
    std::vector<QLineEdit*> inputs;
    b::Step original, draft;
    b::Model context;
    bool active=false,grouped=false;
    Page property=Page::Object;
    mp::gizmo::Placement base;
    std::vector<QString> initial;

    explicit Form(ModelSettings* ownerWidget) : owner(ownerWidget) {
        auto* layout=new QVBoxLayout(owner);
        layout->setContentsMargins(0,0,0,0);
        scroll=new QScrollArea(owner);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        layout->addWidget(scroll);
        auto* buttons=new QHBoxLayout;
        buttons->addStretch();
        revert=new QPushButton(QObject::tr("Revert"),owner);
        revert->setObjectName("builderRevert");
        revert->setAutoDefault(false);
        apply=new QPushButton(QObject::tr("Apply"),owner);
        apply->setObjectName("builderApply");
        apply->setAutoDefault(false);
        apply->setToolTip(QObject::tr("Apply these settings to the model without solving it"));
        buttons->addWidget(revert);
        buttons->addWidget(apply);
        layout->addLayout(buttons);
        QObject::connect(revert,&QPushButton::clicked,owner,[this]{ render(original); });
        QObject::connect(apply,&QPushButton::clicked,owner,[this] {
            try {
                if (owner->onApply) owner->onApply();
            } catch (const std::exception& ex) {
                report(QString::fromUtf8(ex.what()));
            }
        });
    }

    b::Step read() const {
        auto value=draft;
        if (name) value.name=name->text().trimmed().toStdString();
        if (type) value.type=type->currentData().toString().toStdString();
        std::size_t index=0;
        auto next=[&]{ return inputs.at(index++)->text().trimmed().toStdString(); };
        for (auto& arg : value.args) arg=next();
        for (auto& option : value.options) option.second=next();
        return value;
    }
    // A type change can invalidate the old options. Only replace those
    // values on an explicit click so hand-written formulas are never lost
    // simply by browsing the available interfaces.
    const b::Preset* alternative(const b::Step& step) const {
        if (step.call!="mpphysics" && step.call!="mpboundary") return nullptr;
        const std::size_t index=step.call=="mpphysics" ? 1 : 3;
        if (step.args.size()<=index || draft.args[index]==step.args[index]) return nullptr;
        const auto category=b::group(step);
        for (const auto& p : b::presets())
            if (p.group==category && step.args[index]=="\""+p.id+"\"") return &p;
        return nullptr;
    }
    void refresh() {
        if (!active) return;
        const bool edited=dirty();
        if (owner->onDraftChanged) owner->onDraftChanged();
        apply->setEnabled(edited);
        revert->setEnabled(edited);
        feedback->hide();
        if (placing()) return;
        const auto step=read();
        equation->setText(grouped?QObject::tr("Edit the original dimensions and expressions before the transforms. Use Position, Rotation and Scale for the placed body."):text(b::guidance(step)));
        const auto* replacement=alternative(step);
        defaults->setVisible(replacement!=nullptr);
        if (replacement)
            defaults->setText(QObject::tr("Load %1 defaults").arg(text(replacement->title)));
    }
    void report(const QString& error) {
        if (!feedback) return;
        feedback->setText(error);
        feedback->show();
        scroll->ensureWidgetVisible(feedback);
    }

    QWidget* editor(const b::Property& property, const std::string& value, const QString& id, QWidget* page) {
        QWidget* control;
        QLineEdit* input;
        if (property.choices.empty()) {
            input=new QLineEdit(page);
            control=input;
        } else {
            auto* combo=new QComboBox(page);
            combo->setEditable(true);
            combo->setInsertPolicy(QComboBox::NoInsert);
            combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            combo->setMinimumContentsLength(6);
            for (const auto& choice : property.choices) combo->addItem(text(choice));
            input=combo->lineEdit();
            control=combo;
        }
        control->setObjectName(id);
        control->setMinimumWidth(82);
        control->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        control->setAccessibleName(text(property.label));
        // The model size ceiling is larger than QLineEdit's default
        // limit, e.g. a pasted coordinate array can exceed 32 KiB.
        input->setMaxLength(1024*1024);
        input->setText(text(value));
        input->setCursorPosition(0);
        inputs.push_back(input);
        return control;
    }

    bool placing() const {
        return property==Page::Position || property==Page::Rotation || property==Page::Scale;
    }

    bool dirty() const {
        if (!active) return false;
        if (!placing()) return read()!=original;
        for (std::size_t i=0;i<inputs.size();++i)
            if (inputs[i]->text().trimmed()!=initial[i]) return true;
        return false;
    }

    // Compare with the rendered value before parsing. Changing one coordinate
    // must not round the others to the precision shown in the editor.
    mp::gizmo::Placement readPlacement() const {
        if (!placing()) throw std::invalid_argument("Select a transformation property.");
        auto result=base;
        std::size_t i=0;
        auto get=[&](double& value,double unit=1.0) {
            const auto input=inputs.at(i)->text().trimmed();
            if (input==initial.at(i++)) return;
            bool ok=false;
            value=input.toDouble(&ok)*unit;
            if (!ok || !std::isfinite(value)) throw std::invalid_argument("Enter a finite number in each field.");
        };
        if (property==Page::Position) {
            get(result.position[0]);
            get(result.position[1]);
            if (!base.planar) get(result.position[2]);
        } else if (property==Page::Rotation) {
            if (!base.planar) for (auto& v:result.axis) get(v);
            get(result.angle,std::numbers::pi/180);
            if (std::hypot(result.axis[0],result.axis[1],result.axis[2])<=1e-7)
                throw std::invalid_argument("Choose a nonzero rotation axis.");
        } else {
            get(result.factor);
            if (result.factor<=0) throw std::invalid_argument("Enter a positive scale factor.");
        }
        return result;
    }

    void placementFields(QWidget* page,QVBoxLayout* layout) {
        const bool move=property==Page::Position;
        const bool turn=property==Page::Rotation;
        const QString label=move?QObject::tr("Position"):turn?QObject::tr("Rotation"):QObject::tr("Scale");
        layout->addWidget(paragraph(label+QStringLiteral("  ·  ")+text(draft.name),page,true));
        QString anchor=QObject::tr("the transformed origin");
        if (!mp::gizmo::usesOrigin(draft)) {
            if (draft.call=="cadrectangle" || draft.call=="cadbox") anchor=QObject::tr("the original corner");
            else if (draft.call=="cadcylinder" || draft.call=="cadcone") anchor=QObject::tr("the base centre");
            else anchor=QObject::tr("the centre");
        }
        const auto action=move?QObject::tr("Set the coordinates of %1 in model units."):
            turn?QObject::tr("Set the total rotation about %1 in degrees."):
                 QObject::tr("Set the uniform scale about %1. A factor of 1 restores the original size.");
        layout->addWidget(paragraph(action.arg(anchor),page));
        auto* rows=fieldLayout(layout);
        initial.clear();
        auto field=[&](QString name,QString id,double value) {
            auto* box=new QLineEdit(page);
            box->setObjectName("builder"+id);
            box->setAccessibleName(name);
            initial.push_back(QString::number(value,'g',15));
            box->setText(initial.back());
            inputs.push_back(box);
            rows->addRow(name,box);
        };
        if (move) {
            field("X","PositionX",base.position[0]);
            field("Y","PositionY",base.position[1]);
            if (!base.planar) field("Z","PositionZ",base.position[2]);
        } else if (turn) {
            if (!base.planar) {
                field(QObject::tr("Axis X"),"AxisX",base.axis[0]);
                field(QObject::tr("Axis Y"),"AxisY",base.axis[1]);
                field(QObject::tr("Axis Z"),"AxisZ",base.axis[2]);
            }
            field(QObject::tr("Angle (°)"),"Angle",base.angle*180/std::numbers::pi);
            layout->addWidget(paragraph(base.planar?QObject::tr("Positive angles turn counterclockwise in the XY plane."):
                QObject::tr("Use a nonzero axis in world coordinates. For a turn around Z, enter 0, 0 and 1."),page));
        } else {
            field(QObject::tr("Scale factor"),"Scale",base.factor);
        }
        if (mp::gizmo::usesOrigin(draft))
            layout->addWidget(paragraph(QObject::tr("The reference point follows the applied transforms. The original geometry and its expressions stay editable under Dimensions."),page));
    }

    void render(b::Step current, bool preserveScroll=false) {
        const int y=preserveScroll ? scroll->verticalScrollBar()->value() : 0;
        // A remove/add button might still be dispatching its click.
        if (auto* old=scroll->takeWidget()) {
            old->hide();
            old->deleteLater();
        }
        name=nullptr;
        type=nullptr;
        feedback=nullptr;
        equation=nullptr;
        defaults=nullptr;
        inputs.clear();
        apply->setEnabled(false);
        revert->setEnabled(false);
        auto* page=new QWidget;
        auto* layout=new QVBoxLayout(page);
        layout->setSpacing(7);
        draft=std::move(current);
        if (!active) {
            layout->addWidget(paragraph(QObject::tr("Choose a model step to edit its settings."),page));
            layout->addStretch();
            scroll->setWidget(page);
            return;
        }
        if (placing()) placementFields(page,layout);
        else stepFields(page,layout);
        feedback=paragraph({},page,true);
        feedback->setObjectName("builderSettingsError");
        feedback->hide();
        layout->addWidget(feedback);
        layout->addStretch();
        if (name) QObject::connect(name,&QLineEdit::textChanged,page,[this]{ refresh(); });
        if (type) QObject::connect(type,&QComboBox::currentIndexChanged,page,[this]{ refresh(); });
        for (auto* input : inputs)
            QObject::connect(input,&QLineEdit::textChanged,page,[this]{ refresh(); });
        scroll->setWidget(page);
        scroll->verticalScrollBar()->setValue(y);
        refresh();
    }

    void stepFields(QWidget* page,QVBoxLayout* layout) {
        layout->addWidget(paragraph(text(b::title(draft)),page,true));
        equation=paragraph(text(b::guidance(draft)),page);
        equation->setObjectName("builderEquation");
        layout->addWidget(equation);
        defaults=new QPushButton(page);
        defaults->setObjectName("builderLoadDefaults");
        defaults->setAutoDefault(false);
        defaults->setToolTip(QObject::tr("Replace the current options with defaults for the selected type. Keep field names and references."));
        layout->addWidget(defaults);
        QObject::connect(defaults,&QPushButton::clicked,page,[this] {
            auto step=read();
            if (const auto* selected=alternative(step)) {
                step.options=b::preset(selected->id,context).options;
                render(std::move(step),true);
            }
        });
        auto* rows=fieldLayout(layout);
        if (!draft.name.empty() && !grouped) {
            name=new QLineEdit(text(draft.name),page);
            name->setObjectName("builderName");
            name->setToolTip(QObject::tr("Output variable. Update any later references when renaming it."));
            rows->addRow(QObject::tr("Output"),name);
            type=new QComboBox(page);
            type->setObjectName("builderType");
            type->addItem(QObject::tr("Assign existing"),QString(""));
            for (const auto* value : {"record","real","string","matrix","algebra"})
                type->addItem(QString::fromLatin1(value),QString::fromLatin1(value));
            type->setCurrentIndex(type->findData(text(draft.type)));
            rows->addRow(QObject::tr("Declaration"),type);
        }
        const auto args=b::arguments(draft,context);
        for (std::size_t i=0; i<args.size(); ++i) {
            auto* value=editor(args[i],draft.args[i],"builderArg"+text(args[i].key),page);
            rows->addRow(text(args[i].label),value);
        }
        const auto properties=b::settings(draft,context);
        if (!properties.empty() || !draft.options.empty()) {
            layout->addWidget(paragraph(QObject::tr("Settings"),page,true));
            auto* options=fieldLayout(layout);
            for (std::size_t i=0; i<draft.options.size(); ++i) {
                const auto& [key,value]=draft.options[i];
                const b::Property custom{key,key,value,{}};
                const auto* property=findProperty(properties,key);
                if (!property) property=&custom;
                auto* field=editor(*property,value,"builderOption_"+text(key),page);
                field->setToolTip(text(key));
                auto* remove=new QToolButton(page);
                remove->setObjectName("builderRemove_"+text(key));
                remove->setText(QStringLiteral("−"));
                remove->setToolTip(QObject::tr("Remove %1").arg(text(key)));
                remove->setAccessibleName(remove->toolTip());
                auto* row=new QHBoxLayout;
                row->setSpacing(3);
                row->addWidget(field);
                row->addWidget(remove);
                options->addRow(text(property->label),row);
                QObject::connect(remove,&QToolButton::clicked,page,[this,i] {
                    auto step=read();
                    step.options.erase(step.options.begin()+i);
                    render(std::move(step),true);
                });
            }
            auto* line=new QHBoxLayout;
            auto* key=new QComboBox(page);
            key->setEditable(true);
            key->setObjectName("builderOptionKey");
            key->setAccessibleName(QObject::tr("Setting name"));
            key->setInsertPolicy(QComboBox::NoInsert);
            key->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            key->setMinimumContentsLength(7);
            key->lineEdit()->setPlaceholderText(QObject::tr("Setting name"));
            for (const auto& item : properties) {
                const auto present=[&](const auto& pair){ return pair.first==item.key; };
                if (std::none_of(draft.options.begin(),draft.options.end(),present)) key->addItem(text(item.key));
            }
            line->addWidget(key,1);
            auto* add=new QPushButton(QObject::tr("Add"),page);
            add->setObjectName("builderAddOption");
            add->setAutoDefault(false);
            add->setToolTip(QObject::tr("Add the selected setting or enter its Studio option name"));
            line->addWidget(add);
            layout->addLayout(line);
            QObject::connect(add,&QPushButton::clicked,page,[this,key] {
                const auto id=key->currentText().trimmed();
                const auto nameKey=id.toStdString();
                if (id.isEmpty()) return report(QObject::tr("Choose a setting or enter its key."));
                auto step=read();
                for (const auto& pair : step.options)
                    if (pair.first==nameKey) return report(QObject::tr("This setting already exists."));
                const auto available=b::settings(step,context);
                const auto* property=findProperty(available,nameKey);
                step.options.emplace_back(nameKey,property ? property->initial : "");
                render(std::move(step),true);
                auto* last=inputs.back();
                last->setFocus();
                last->selectAll();
                scroll->ensureWidgetVisible(last);
            });
        }

        if (!draft.call.empty())
            layout->addWidget(paragraph(QObject::tr("Keep string literals and formula text in double quotes."),page));
    }
};

ModelSettings::ModelSettings(QWidget* parent) : QWidget(parent), form(std::make_unique<Form>(this)) { clear(); }
ModelSettings::~ModelSettings() = default;

void ModelSettings::edit(const b::Step& step, const b::Model& context, bool grouped) {
    form->property=Page::Object;
    form->grouped=grouped;
    form->active=true;
    form->context=context;
    form->original=step;
    form->render(step);
}

void ModelSettings::editPlacement(Page page, const b::Step& body, const mp::gizmo::Placement& placement) {
    form->property=page;
    form->base=placement;
    form->original=body;
    form->active=true;
    form->context={};
    form->render(body);
}

mp::gizmo::Placement ModelSettings::placement() const { return form->readPlacement(); }

void ModelSettings::clear() {
    form->property=Page::Object;
    form->active=false;
    form->context={};
    form->original={};
    form->render({});
}

bool ModelSettings::changed() const { return form->dirty(); }

b::Step ModelSettings::step() const {
    if (!form->active || form->placing()) throw std::invalid_argument("Select a model step first.");
    auto step=form->read();
    if (step.name.empty() && !form->original.name.empty()) throw std::invalid_argument("Enter an output variable.");
    for (const auto& arg : step.args)
        if (arg.empty()) throw std::invalid_argument("Each argument needs a Studio expression.");
    for (const auto& [key,value] : step.options)
        if (value.empty()) throw std::invalid_argument("Enter a value for "+key+" or remove the setting.");
    // Validate using earlier declarations so indexing expressions retain their meaning.
    auto model=form->context;
    model.steps.push_back(step);
    (void)b::source(model);
    return step;
}
} // namespace penta::ide
