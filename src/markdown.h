#pragma once
#include <QTextEdit>

// Disposable, read-only rendering of the active tab. No access to file or session state.
class MarkdownPreview final : public QTextEdit {
    void wheelEvent(QWheelEvent *event) override;
    QMimeData *createMimeDataFromSelection() const override;

  public:
    MarkdownPreview();
    // Returns a user-facing reason to stay in Text, or an empty string on success.
    QString render(const QTextDocument &source, const QFont &font);
};
