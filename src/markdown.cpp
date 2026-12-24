#include "markdown.h"
#include <QCoreApplication>
#include <QMimeData>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTextTable>
#include <ranges>

namespace {
// QTextDocument can otherwise resolve local paths during layout. Block resolution even
// before we remove the image objects, and never hand an image to a printer or clipboard.
class PreviewDocument final : public QTextDocument {
    QVariant loadResource(int, const QUrl &) override {
        return QImage();
    }

  public:
    using QTextDocument::QTextDocument;
};

#if QT_CONFIG(textmarkdownreader)
void removeResources(QTextDocument &doc) {
    struct Span {
        int start, length;
        QTextCharFormat format;
    };
    QList<Span> objects;
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            auto fragment = it.fragment();
            const auto format = fragment.charFormat();
            if (format.isImageFormat() || format.isAnchor())
                objects.append({fragment.position(), fragment.length(), format});
        }
    }
    QTextCursor cursor(&doc);
    for (const auto &span : std::as_const(objects) | std::views::reverse) {
        auto format = span.format;
        cursor.setPosition(span.start);
        cursor.setPosition(span.start + span.length, QTextCursor::KeepAnchor);
        if (format.isImageFormat()) {
            const auto alt = format.stringProperty(QTextFormat::ImageAltText);
            const auto label =
                alt.isEmpty() ? QCoreApplication::translate("MarkdownPreview", "[Image]") : alt;
            // Adjacent images with identical formatting share one text fragment.
            cursor.insertText(label.repeated(span.length), QTextCharFormat());
        } else {
            format.clearProperty(QTextFormat::IsAnchor);
            format.clearProperty(QTextFormat::AnchorHref);
            format.clearProperty(QTextFormat::TextToolTip);
            format.clearForeground();
            format.setFontUnderline(false);
            cursor.setCharFormat(format);
        }
    }
}

void styleBlocks(QTextDocument &doc) {
    for (auto block = doc.begin(); block.isValid(); block = block.next()) {
        auto format = block.blockFormat();
        if (format.hasProperty(QTextFormat::BlockCodeFence)) {
            format.setBackground(QColor(128, 128, 128, 36));
            format.setLeftMargin(12);
            format.setRightMargin(12);
            QTextCursor(block).setBlockFormat(format);
        } else if (format.intProperty(QTextFormat::BlockQuoteLevel) > 0) {
            QTextCharFormat quote;
            quote.setFontItalic(true);
            QTextCursor cursor(block);
            cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(quote);
        }
    }
    // Qt can carry paragraph margins and weight into the first cell after fenced code.
    for (auto *frame : doc.rootFrame()->childFrames()) {
        auto *table = qobject_cast<QTextTable *>(frame);
        if (!table)
            continue;
        auto style = table->format();
        style.setCellPadding(7);
        style.setTopMargin(12);
        style.setBorderBrush(QColor(128, 128, 128, 140));
        table->setFormat(style);
        QTextCharFormat header;
        header.setFontWeight(QFont::Bold);
        for (int column = 0; column < table->columns(); ++column) {
            const auto cell = table->cellAt(0, column);
            auto cursor = cell.firstCursorPosition();
            // A fence can leave an empty paragraph inside the first header cell.
            if (cursor.block().text().isEmpty() && cursor.position() < cell.lastPosition())
                cursor.deleteChar();
            auto format = cursor.blockFormat();
            format.setTopMargin(0);
            format.setBottomMargin(0);
            cursor.setBlockFormat(format);
            cursor.setPosition(cell.lastPosition(), QTextCursor::KeepAnchor);
            cursor.mergeCharFormat(header);
        }
    }
}
#endif
} // namespace

MarkdownPreview::MarkdownPreview() {
    setObjectName("markdownPreview");
    setAccessibleName(QCoreApplication::translate("MarkdownPreview", "Markdown preview"));
    setDocument(new PreviewDocument(this));
    setReadOnly(true);
    setAcceptDrops(false);
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    setFrameStyle(QFrame::NoFrame);
    document()->setDocumentMargin(22);
    setUndoRedoEnabled(false);
}

QString MarkdownPreview::render(const QTextDocument &source, const QFont &font) {
#if QT_CONFIG(textmarkdownreader)
    constexpr int maxUnits = 256 * 1024;
    // The final paragraph separator is implicit.
    if (source.characterCount() - 1 > maxUnits)
        return QCoreApplication::translate("MarkdownPreview",
                                           "This note is too large for Markdown preview. Keep "
                                           "editing in Text or preview a smaller excerpt.");
    auto &doc = *document();
    doc.setLayoutEnabled(false);
    doc.setDefaultFont(font);
    doc.setMarkdown(source.toRawText().replace(QChar::ParagraphSeparator, '\n'),
                    QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) |
                        QTextDocument::MarkdownNoHTML);
    removeResources(doc);
    styleBlocks(doc);
    doc.setLayoutEnabled(true);
    moveCursor(QTextCursor::Start);
    return {};
#else
    Q_UNUSED(source)
    Q_UNUSED(font)
    return QCoreApplication::translate(
        "MarkdownPreview", "This Qt build has no Markdown reader. Continue editing in Text.");
#endif
}
QMimeData *MarkdownPreview::createMimeDataFromSelection() const {
    auto *data = new QMimeData;
    data->setText(textCursor().selection().toPlainText());
    return data;
}

void MarkdownPreview::wheelEvent(QWheelEvent *event) {
    // QTextEdit applies independent Ctrl+wheel zoom in read-only mode. Match Text scrolling.
    QAbstractScrollArea::wheelEvent(event);
}
