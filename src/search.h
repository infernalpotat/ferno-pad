#pragma once
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>

// Non-modal, always targets the selected tab.
class SearchBar : public QWidget {
    QPointer<QPlainTextEdit> editor;
    QLabel *result = new QLabel;
    QCheckBox *wrap = new QCheckBox(tr("Wrap around"));
    QWidget *replaceRow = new QWidget;
    QTextDocument::FindFlags flags() const;

  public:
    QLineEdit *query = new QLineEdit;
    QLineEdit *replacement = new QLineEdit;
    QCheckBox *whole = new QCheckBox(tr("Whole words"));
    QCheckBox *matchCase = new QCheckBox(tr("Match case"));
    SearchBar();
    void attach(QPlainTextEdit *page);
    void reveal(bool replace);
    bool find(bool backward);
    void replaceOne();
    void replaceAll();
};
