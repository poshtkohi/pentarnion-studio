void WorksheetEditor::insertMath() {
    const auto index = activeIndex();
    if (index >= 0 && m_model.cells[index].kind == worksheet::CellKind::Code &&
        m_model.cells[index].source.empty() && !m_model.cells[index].math) {
        commitMathInput(m_ranges.at(index).id, worksheet::MathNode{});
    } else {
        const auto previousCount = m_ranges.size();
        insert(worksheet::CellKind::Code, worksheet::MathNode{});
        if (m_ranges.size() == previousCount) return;
    }
    const auto active = activeIndex();
    if (active < 0) return;
    if (auto* input = m_mathInputs.value(m_ranges.at(active).id)) {
        layoutOutputs();
        m_surface->ensureCursorVisible();
        input->focusEquation();
    }
}

void WorksheetEditor::insertMathItem(const QString& item, bool isTemplate) {
    const auto index = activeIndex();
    if (index < 0) return;
    auto* input = m_mathInputs.value(m_ranges.at(index).id);
    if (!input && m_model.cells[index].kind == worksheet::CellKind::Code && m_model.cells[index].source.empty()) {
        const auto key = m_ranges.at(index).id;
        commitMathInput(key, worksheet::MathNode{});
        input = m_mathInputs.value(key);
        if (input) layoutOutputs();
    }
    if (!input) {
        emit statusMessage(tr("Place the caret in an equation or use + Math to start one."));
        return;
    }
    const bool changed = isTemplate ? input->insertTemplate(item) : input->insertSymbol(item);
    if (!changed)
        emit statusMessage(tr("This symbol or template cannot be inserted here. Change the selection or use + Math for a new equation."));
}

QString WorksheetEditor::graphicalHelpToken() const {
    const auto index = activeIndex();
    if (index < 0) return {};
    if (const auto* input = m_mathInputs.value(m_ranges.at(index).id)) return input->helpToken();
    return {};
}

void WorksheetEditor::selectMathGroup(const QString& key) {
    const int index = position(key);
    if (index < 0) return;
    const int start = m_ranges.at(index).start;
    if (m_surface->textCursor().position() == start && !m_surface->textCursor().hasSelection()) return;
    auto cursor = m_surface->textCursor();
    cursor.setPosition(start);
    m_surface->setTextCursor(cursor);
}

void WorksheetEditor::commitMathInput(const QString& key, const worksheet::MathNode& math) {
    const int index = position(key);
    if (index < 0 || m_model.cells[index].math == math) return;
    const auto group = m_ranges.at(index);
    QTextCursor cursor(m_surface->document());
    cursor.setPosition(group.start);
    cursor.setPosition(group.end, QTextCursor::KeepAnchor);
    const bool legacyNames = m_model.cells[index].legacyMathNames && !worksheet::hasUnicodeCodeNames(math);
    const auto format = mathFormat(key, math, legacyNames);
    if (m_model.cells[index].math) cursor.setCharFormat(format);
    else cursor.insertText(QString(QChar::ObjectReplacementCharacter), format);
    if (const int updated = position(key); updated >= 0 && m_model.cells[updated].math != math)
        synchronizeDocument();
    queueLayout();
}

void WorksheetEditor::updateMathInputs() {
    for (const auto& key : m_mathInputs.keys()) {
        const int index = position(key);
        if (index >= 0 && m_model.cells[index].math) continue;
        if (auto* input = m_mathInputs.take(key)) {
            input->hide();
            input->deleteLater();
        }
        m_mathHeights.remove(key);
    }
    for (const auto& cell : m_model.cells) {
        if (!cell.math) continue;
        const auto key = id(cell);
        if (auto* widget = m_mathInputs.value(key)) {
            widget->restore(*cell.math);
            continue;
        }
        auto* input = new WorksheetMathInput(*cell.math,
            [this, key](const auto& math) { commitMathInput(key, math); },
            [this, key] { selectMathGroup(key); emit runRequested(false); },
            [this, key] { m_lastEquationGroup = key; selectMathGroup(key); },
            [this] { undo(); }, [this] { redo(); }, m_surface->viewport());
        connect(input->equationEditor(), &WorksheetEquationEdit::selectionChanged, this, &WorksheetEditor::changed);
        input->setEditorFont(m_surface->font());
        input->observeWheel(this);
        input->hide();
        m_mathInputs.insert(key, input);
    }
}

QString WorksheetEditor::incompleteMathGroup(bool all, bool throughCursor) const {
    const int active = activeIndex();
    const int first = all || throughCursor ? 0 : std::max(0, active);
    const int last = all && !throughCursor ? static_cast<int>(m_model.cells.size()) - 1 : active;
    for (int i = first; i <= last; ++i) {
        const auto& cell = m_model.cells[i];
        if (cell.math && cell.source.empty())
            return tr("Complete the mathematical input in group %1 before running it.").arg(i + 1);
    }
    return {};
}

WorksheetEditor::AssistantContext WorksheetEditor::assistantContext() const {
    AssistantContext context;
    const int index = activeIndex();
    if (index < 0) return context;
    const auto& cell = m_model.cells[index];
    if (cell.kind != worksheet::CellKind::Code) return context;
    context.groupId = id(cell);
    context.source = QString::fromStdString(cell.source);
    context.algebraId = QString::fromStdString(m_model.algebra);
    context.languageVersion = QString::fromStdString(m_model.language);
    context.gamma = m_model.gamma;
    context.revision = m_revision;
    if (cell.history.execution && cell.history.status != "stale") {
        context.algebraId = QString::fromStdString(cell.history.algebra);
        context.gamma = cell.history.gamma;
    }
    const auto cursor = m_surface->textCursor();
    const auto& range = m_ranges.at(index);
    if (auto* input = m_mathInputs.value(range.id)) {
        context.selection = input->selectedText();
    } else if (cursor.hasSelection() && range.start <= cursor.selectionStart() && cursor.selectionEnd() <= range.end) {
        context.selection = sourceText(cursor);
    }
    return context;
}

QString WorksheetEditor::earlierAlgebraDeclarations(const QString& key) const {
    QString declarations;
    const int last = position(key);
    for (int index = 0; index < last; ++index) {
        const auto& cell = m_model.cells[index];
        if (cell.kind != worksheet::CellKind::Code) continue;
        const auto& source = cell.source;
        const auto lexed = language::lex(source);
        static constexpr std::string_view names[] = {"use_algebra", "algebra", "pentarnion", "element"};
        std::size_t start = std::string::npos;
        bool newStatement = true;
        std::size_t previous = 0;
        for (const auto& token : lexed.tokens) {
            const auto text = std::string_view(source).substr(token.span.offset, token.span.length);
            const auto gap = std::string_view(source).substr(previous, token.span.offset - previous);
            previous = token.span.offset + token.span.length;
            if (gap.find('\n') != std::string_view::npos && start == std::string::npos) newStatement = true;
            if (token.kind == language::TokenKind::Comment || token.kind == language::TokenKind::EndOfFile) continue;
            if (newStatement && std::find(std::begin(names), std::end(names), text) != std::end(names))
                start = token.span.offset;
            newStatement = text == ";";
            if (newStatement && start != std::string::npos) {
                const auto line = std::string_view(source).substr(start, previous - start);
                if (line.size() <= 1024) declarations += QString::fromUtf8(line.data(), line.size()) + '\n';
                start = std::string::npos;
                if (declarations.size() >= 4096) return declarations.left(4096);
            }
        }
        if (start != std::string::npos && source.size() - start <= 1024)
            declarations += QString::fromUtf8(source.data() + start, source.size() - start).trimmed() + '\n';
    }
    return declarations.left(4096);
}
