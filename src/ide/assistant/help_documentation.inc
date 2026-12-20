namespace {
constexpr qsizetype maximumDocumentationFiles = 2048;
constexpr qsizetype maximumDocumentationReferences = 3072;
constexpr qsizetype maximumDocumentationFileBytes = 1024 * 1024;
constexpr qsizetype maximumDocumentationBytes = 16 * 1024 * 1024;
constexpr qsizetype maximumReferenceCharacters = 48 * 1024;

QJsonObject exampleCategoryTitles(const QDir& root, const QString& prefix) {
    const QFileInfo info(root.filePath(QStringLiteral("examples/categories.json")));
    if (!info.isFile() || info.isSymLink() || !info.canonicalFilePath().startsWith(prefix))
        return {};
    QFile file(info.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) return {};
    constexpr qint64 maximumBytes = 64 * 1024;
    const auto bytes = file.read(maximumBytes + 1);
    if (bytes.size() > maximumBytes) return {};
    return QJsonDocument::fromJson(bytes).object().value(QStringLiteral("categories")).toObject();
}

QStringList documentationFiles(const QDir& root, const std::atomic_bool* cancel) {
    QStringList files;
    QSet<QString> seen;
    const auto rootPath = root.absolutePath();
    const auto prefix = rootPath.endsWith(QLatin1Char('/')) ? rootPath : rootPath + QLatin1Char('/');
    const auto stopped = [&] { return cancel && cancel->load(); };
    const auto add = [&](const QFileInfo& info) {
        if (files.size() >= maximumDocumentationFiles || !info.isFile() || info.isSymLink())
            return;
        const auto path = info.absoluteFilePath();
        if (!seen.contains(path)) {
            files.append(path);
            seen.insert(path);
        }
    };
    const auto find = [&](const QString& subdirectory, const QStringList& filters, qsizetype count) {
        const auto limit = std::min(maximumDocumentationFiles, files.size() + count);
        const auto scan = [&](auto&& self, const QDir& directory, int depth) -> void {
            if (stopped() || files.size() >= limit || depth > 16)
                return;
            if (!directory.canonicalPath().startsWith(prefix))
                return;
            const auto entries = directory.entryInfoList(
                filters, QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                QDir::Name);
            for (const auto& info : entries) {
                if (stopped() || files.size() >= limit)
                    return;
                if (info.isDir())
                    self(self, QDir(info.absoluteFilePath()), depth + 1);
                else
                    add(info);
            }
        };
        scan(scan, QDir(root.filePath(subdirectory)), 0);
    };

    add(QFileInfo(root.filePath(QStringLiteral("language.txt"))));
    for (const auto& guide : {
            QStringLiteral("docs/ml-tensors.md"),
            QStringLiteral("docs/ml-training.md"),
            QStringLiteral("docs/ml-differentiable-algebra.md"),
            QStringLiteral("docs/ml-expression-tree-ranker.md"),
            QStringLiteral("docs/lean-ordered-evidence.md"),
            QStringLiteral("docs/exact-quadratic-algebra.md"),
            QStringLiteral("docs/special-functions.md"),
            QStringLiteral("docs/statistics.md"),
            QStringLiteral("docs/interpolation.md"),
            QStringLiteral("docs/geometry-and-meshing.md"),
            QStringLiteral("docs/multiphysics-modelling.md"),
            QStringLiteral("docs/interactive-controls-animation.md"),
            QStringLiteral("docs/parallel-programming.md"),
            QStringLiteral("docs/pre-ml-catalogue-implementation.md"),
            QStringLiteral("docs/research-operation-capabilities.md")})
        add(QFileInfo(root.filePath(guide)));

    const auto rootGuides = root.entryInfoList({QStringLiteral("*_GUIDE.txt")},
        QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const auto& guide : rootGuides) {
        if (stopped() || files.size() >= 64)
            break;
        add(guide);
    }

    const QStringList exampleFilters{
        QStringLiteral("*.p"), QStringLiteral("*.pw"), QStringLiteral("README.txt")};
    find(QStringLiteral("examples/core-programming/data-structures"), exampleFilters, 32);
    find(QStringLiteral("examples/machine-learning/ml-tensors"), exampleFilters, 16);
    find(QStringLiteral("examples/machine-learning/ml-training"), exampleFilters, 16);
    find(QStringLiteral("examples/machine-learning/ml-differentiable-algebra"), exampleFilters, 16);
    find(QStringLiteral("examples/machine-learning/ml-expression-tree-ranker"), exampleFilters, 16);
    find(QStringLiteral("examples/algebra-and-identities/lean-ordered-evidence"), exampleFilters, 16);
    find(QStringLiteral("examples/algebra-and-identities/exact-quadratic-algebra"), exampleFilters, 16);
    find(QStringLiteral("examples/special-functions"), exampleFilters, 24);
    find(QStringLiteral("examples/statistics"), exampleFilters, 24);
    find(QStringLiteral("examples/interpolation"), exampleFilters, 24);
    find(QStringLiteral("examples/geometry-and-meshing"), exampleFilters, 24);
    find(QStringLiteral("examples/multiphysics"), exampleFilters, 160);
    find(QStringLiteral("examples/visualization/interactive-controls-animation"), exampleFilters, 8);
    find(QStringLiteral("examples/parallel-computing/parallel-programming"), exampleFilters, 16);

    // Keep guides and specifications reachable as the example collection grows.
    const QStringList documentationFilters{QStringLiteral("*.txt"), QStringLiteral("*.md")};
    find(QStringLiteral("docs"), documentationFilters, 256);
    find(QStringLiteral("specs"), documentationFilters, 320);
    find(QStringLiteral("examples"), exampleFilters, maximumDocumentationFiles);
    return files;
}

QString markdownTitle(QString heading) {
    heading = heading.trimmed();
    while (heading.startsWith(QLatin1Char('#')))
        heading.remove(0, 1);
    return heading.trimmed();
}

struct MarkdownSection {
    qsizetype offset;
    int line;
    QString title;
};

QList<MarkdownSection> markdownSections(const QString& text) {
    QList<MarkdownSection> sections;
    if (text.size() <= maximumReferenceCharacters)
        return sections;
    QChar fence;
    qsizetype fenceLength = 0;
    qsizetype offset = 0;
    int lineNumber = 1;
    for (const auto& original : text.split(QLatin1Char('\n'))) {
        const auto line = original.trimmed();
        if (!line.isEmpty()) {
            const auto first = line.front();
            qsizetype repeated = 0;
            if (first == QLatin1Char('~') || first == QChar(0x60)) {
                while (repeated < line.size() && line[repeated] == first)
                    ++repeated;
            }
            if (fenceLength != 0) {
                if (first == fence && repeated >= fenceLength && line.mid(repeated).trimmed().isEmpty())
                    fenceLength = 0;
            } else if (repeated >= 3) {
                fence = first;
                fenceLength = repeated;
            } else if (line.startsWith(QStringLiteral("## ")) ||
                       line.startsWith(QStringLiteral("### "))) {
                sections.append({offset, lineNumber, markdownTitle(line)});
            }
        }
        offset += original.size() + 1;
        ++lineNumber;
    }
    return sections;
}
} // namespace

QList<CopilotReference> loadDocumentationReferences(const QString& root,
                                                     const std::atomic_bool* cancel) {
    QList<CopilotReference> result;
    const auto canonical = QFileInfo(root).canonicalFilePath();
    if (canonical.isEmpty())
        return result;

    const QDir directory(canonical);
    const auto prefix = canonical.endsWith(QLatin1Char('/')) ? canonical : canonical + QLatin1Char('/');
    const auto categoryTitles = exampleCategoryTitles(directory, prefix);
    auto bytes = qsizetype{0};
    const QRegularExpression languageSection(QStringLiteral("(?m)^L([0-9]{2,3})[.]\\s+([^\\r\\n]+)"));

    for (const auto& path : documentationFiles(directory, cancel)) {
        if (cancel && cancel->load())
            return {};
        if (result.size() >= maximumDocumentationReferences || bytes >= maximumDocumentationBytes)
            break;
        const QFileInfo info(path);
        if (info.size() < 1 || info.size() > maximumDocumentationFileBytes ||
            info.size() > maximumDocumentationBytes - bytes)
            continue;
        if (!info.canonicalFilePath().startsWith(prefix))
            continue;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const auto data = file.read(std::min(maximumDocumentationFileBytes,
            maximumDocumentationBytes - bytes) + 1);
        if (data.size() > maximumDocumentationFileBytes ||
            data.size() > maximumDocumentationBytes - bytes || data.contains('\0'))
            continue;
        bytes += data.size();
        auto text = QString::fromUtf8(data);
        const auto relative = directory.relativeFilePath(path);
        const auto suffix = info.suffix().toLower();
        QString categoryTitle;
        if ((suffix == QStringLiteral("p") || suffix == QStringLiteral("pw")) &&
            relative.startsWith(QStringLiteral("examples/"))) {
            categoryTitle = categoryTitles.value(relative.section(QLatin1Char('/'), 1, 1)).toString().simplified();
            if (categoryTitle.size() > 120) categoryTitle.clear();
        }
        if (suffix == QStringLiteral("pw")) {
            try {
                const auto sheet = worksheet::decode(
                    std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
                text.clear();
                for (const auto& cell : sheet.cells) {
                    if (cell.kind != worksheet::CellKind::Code)
                        continue;
                    if (!text.isEmpty())
                        text += QStringLiteral("\n\n");
                    text += QString::fromStdString(cell.source);
                }
                if (text.isEmpty())
                    continue;
            } catch (const std::exception&) {
                continue;
            }
        }

        const auto add = [&](QString title, QString body, int line, const QString& keySuffix = {}) {
            if (result.size() >= maximumDocumentationReferences)
                return;
            if (body.size() > maximumReferenceCharacters) {
                body.truncate(maximumReferenceCharacters);
                body += QStringLiteral("\n[Documentation excerpt. Open the source for the complete section.]");
            }
            const auto id = QStringLiteral("PENTA-doc-") + QString::fromLatin1(
                QCryptographicHash::hash((relative + keySuffix).toUtf8(),
                    QCryptographicHash::Sha256).toHex().left(24));
            result.append({id, std::move(title), relative + QLatin1Char(':') + QString::number(line),
                           std::move(body), categoryTitle});
        };

        if (info.fileName() == QStringLiteral("language.txt")) {
            QList<QRegularExpressionMatch> sections;
            auto scan = languageSection.globalMatch(text);
            while (scan.hasNext())
                sections.append(scan.next());
            if (!sections.isEmpty()) {
                for (qsizetype index = 0; index < sections.size(); ++index) {
                    const auto start = sections[index].capturedStart();
                    const auto end = index + 1 < sections.size() ?
                        sections[index + 1].capturedStart() : text.size();
                    add(QStringLiteral("L") + sections[index].captured(1) + QStringLiteral(" · ") +
                        sections[index].captured(2), text.mid(start, end - start),
                        text.left(start).count(QLatin1Char('\n')) + 1, QString::number(index));
                }
                continue;
            }
        }

        const bool markdown = suffix == QStringLiteral("md");
        auto title = text.section(QLatin1Char('\n'), 0, 0).trimmed();
        if (markdown)
            title = markdownTitle(title);
        if (title.isEmpty() || title.size() > 160)
            title = relative;
        if (suffix == QStringLiteral("p") || suffix == QStringLiteral("pw"))
            title = QStringLiteral("Example: ") + relative;

        const auto sections = markdown ? markdownSections(text) : QList<MarkdownSection>{};
        if (sections.isEmpty()) {
            add(title, text, 1);
            continue;
        }
        if (sections.first().offset > 0)
            add(title, text.left(sections.first().offset), 1);
        for (qsizetype index = 0; index < sections.size(); ++index) {
            const auto& section = sections[index];
            const auto end = index + 1 < sections.size() ? sections[index + 1].offset : text.size();
            add(title + QStringLiteral(" · ") + section.title,
                text.mid(section.offset, end - section.offset), section.line,
                QStringLiteral("#section-") + QString::number(index + 1));
        }
    }
    return result;
}
