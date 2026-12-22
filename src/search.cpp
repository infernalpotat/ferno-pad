#include "search.h"
#include <QBoxLayout>
#include <QPushButton>
#include <QShortcut>
SearchBar::SearchBar() {
    auto *layout = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    auto *options = new QHBoxLayout;
    auto *second = new QHBoxLayout(replaceRow);
    second->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(row);
    layout->addWidget(replaceRow);
    layout->addLayout(options);
    auto button = [this](QHBoxLayout *line, QString label, auto action) {
        auto *b = new QPushButton(label);
        line->addWidget(b);
        connect(b, &QPushButton::clicked, this, action);
    };
    query->setPlaceholderText(tr("Find"));
    query->setAccessibleName(tr("Find text"));
    query->setClearButtonEnabled(true);
    row->addWidget(query);
    button(row, tr("Previous"), [this] { find(true); });
    button(row, tr("Next"), [this] { find(false); });
    auto dismiss = [this] {
        hide();
        if (editor)
            editor->setFocus();
    };
    button(row, tr("Close"), dismiss);
    new QShortcut(QKeySequence(Qt::Key_Escape), this, dismiss);
    replacement->setPlaceholderText(tr("Replace with"));
    replacement->setAccessibleName(tr("Replacement text"));
    second->addWidget(replacement);
    button(second, tr("Replace"), [this] { replaceOne(); });
    button(second, tr("Replace all"), [this] { replaceAll(); });
    wrap->setChecked(true);
    for (auto *box : {matchCase, whole, wrap})
        options->addWidget(box);
    options->addStretch();
    options->addWidget(result);
    connect(query, &QLineEdit::returnPressed, this, [this] { find(false); });
    connect(query, &QLineEdit::textChanged, result, &QLabel::clear);
    connect(replacement, &QLineEdit::returnPressed, this, &SearchBar::replaceOne);
    hide();
}
void SearchBar::attach(QPlainTextEdit *page) {
    editor = page;
    result->clear();
}
void SearchBar::reveal(bool replace) {
    auto text = editor->textCursor().selectedText();
    if (!text.isEmpty() && !text.contains(QChar::ParagraphSeparator))
        query->setText(text);
    replaceRow->setVisible(replace);
    show();
    query->setFocus();
    query->selectAll();
}
QTextDocument::FindFlags SearchBar::flags() const {
    QTextDocument::FindFlags options;
    options.setFlag(QTextDocument::FindCaseSensitively, matchCase->isChecked());
    options.setFlag(QTextDocument::FindWholeWords, whole->isChecked());
    return options;
}
bool SearchBar::find(bool backward) {
    if (!editor || query->text().isEmpty())
        return false;
    auto options = flags();
    options.setFlag(QTextDocument::FindBackward, backward);
    auto *doc = editor->document();
    auto found = doc->find(query->text(), editor->textCursor(), options);
    if (found.isNull() && wrap->isChecked())
        found = doc->find(query->text(), backward ? doc->characterCount() - 1 : 0, options);
    result->setText(found.isNull() ? tr("No matches") : QString());
    if (found.isNull())
        return false;
    editor->setTextCursor(found);
    return true;
}
void SearchBar::replaceOne() {
    if (!editor || query->text().isEmpty())
        return;
    auto selected = editor->textCursor();
    auto candidate = editor->document()->find(query->text(), selected.selectionStart(), flags());
    if (candidate.selectionStart() != selected.selectionStart() ||
        candidate.selectionEnd() != selected.selectionEnd() || candidate.isNull()) {
        if (!find(false))
            return;
        selected = editor->textCursor();
    }
    selected.insertText(replacement->text());
    editor->setTextCursor(selected);
    find(false);
}
void SearchBar::replaceAll() {
    if (!editor || query->text().isEmpty())
        return;
    auto *doc = editor->document();
    QTextCursor group(doc);
    group.beginEditBlock();
    int count = 0;
    int start = 0;
    while (true) {
        auto match = doc->find(query->text(), start, flags());
        if (match.isNull())
            break;
        match.insertText(replacement->text());
        start = match.position();
        ++count;
    }
    group.endEditBlock();
    result->setText(tr("Replaced %1").arg(count));
}
