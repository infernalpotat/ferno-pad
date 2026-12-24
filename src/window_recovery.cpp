#include "window.h"
#include <QApplication>
#include <QCloseEvent>
#include <QDialog>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QVBoxLayout>

namespace {
enum Choice { Cancel = QDialog::Rejected, Keep, Retry, SaveAs, Discard, QuitWithoutTabs };
enum class Prompt { Save, Confirm, Session };

int ask(QWidget *parent, Prompt prompt, const QString &text) {
    QDialog dialog(parent);
    dialog.setWindowTitle(prompt == Prompt::Session
                              ? QCoreApplication::translate("Window", "Tab list not saved")
                              : QCoreApplication::translate("Window", "Unsaved changes"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *message = new QLabel;
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    message->setText(text);
    layout->addWidget(message);
    auto add = [&](Choice choice, const QString &id, const QString &label) {
        auto *button = new QPushButton(label);
        button->setObjectName(id);
        button->setAutoDefault(false);
        layout->addWidget(button);
        QObject::connect(button, &QPushButton::clicked, &dialog,
                         [&dialog, choice] { dialog.done(choice); });
        return button;
    };
    if (prompt == Prompt::Session) {
        dialog.setObjectName("sessionFailure");
        add(QuitWithoutTabs, "quitWithoutTabs",
            QCoreApplication::translate("Window", "Quit without saving tab list"));
    } else if (prompt == Prompt::Confirm) {
        dialog.setObjectName("confirmDiscard");
        add(Discard, "confirm", QCoreApplication::translate("Window", "Discard Unsaved Edits"));
    } else {
        dialog.setObjectName("saveFailure");
        add(Keep, "keepDraft", QCoreApplication::translate("Window", "Keep as Draft"));
        add(Retry, "retrySave", QCoreApplication::translate("Window", "Retry"));
        add(SaveAs, "saveCopy", QCoreApplication::translate("Window", "Save As…"));
        add(Discard, "discardChanges",
            QCoreApplication::translate("Window", "Discard Unsaved Edits…"));
    }
    auto *cancel = add(Cancel, "cancelClose", QCoreApplication::translate("Window", "Cancel"));
    cancel->setDefault(true);
    cancel->setFocus();
    return dialog.exec();
}
} // namespace

bool Window::keepDraft(Page *page) {
    try {
        page->saveAs(session.newDraftPath(), {}, {});
    } catch (const Problem &error) {
        report(
            QCoreApplication::translate("Window", "Could not keep a draft. %1").arg(error.message));
        return false;
    }
    page->setWindowTitle(QCoreApplication::translate("Window", "Untitled %1").arg(++untitled));
    labels();
    refresh();
    return true;
}

Window::CloseResult Window::saveForClose(Page *page) {
    if (page->flush())
        return CloseResult::Saved;
    const auto previous = tabs->currentIndex();
    // Selecting the problem tab must not require a session write on a full disk.
    {
        QScopedValueRollback<bool> pause(restoring, true);
        tabs->setCurrentIndex(pages->indexOf(page));
    }
    const auto name = page->backup().isEmpty() ? draftTitle(page) : page->path();
    auto question =
        QCoreApplication::translate(
            "Window",
            "Could not save %1. %2\n\nKeep as Draft saves "
            "this text privately and reopens it next time without writing to the original again.")
            .arg(name, page->error());
    switch (ask(this, Prompt::Save, question)) {
    case Keep:
        return keepDraft(page) ? CloseResult::Kept : CloseResult::Cancelled;
    case Retry:
        return page->flush(true) ? CloseResult::Saved : CloseResult::Cancelled;
    case SaveAs:
        return saveAs() ? CloseResult::Saved : CloseResult::Cancelled;
    case Discard:
        question =
            QCoreApplication::translate("Window", "Permanently discard the unsaved edits in %1? "
                                                  "This leaves the last saved file untouched.")
                .arg(name);
        if (ask(this, Prompt::Confirm, question) == Discard) {
            QScopedValueRollback<bool> pause(restoring, true);
            tabs->setCurrentIndex(previous);
            return CloseResult::Discarded;
        }
        break;
    }
    return CloseResult::Cancelled;
}

void Window::closeEvent(QCloseEvent *event) {
    event->ignore();
    if (QApplication::activeModalWidget())
        return;
    bool keptDraft = false;
    for (int i = 0; i < tabs->count(); ++i) {
        const auto result = saveForClose(at(i));
        if (result == CloseResult::Cancelled) {
            if (keptDraft)
                record();
            return;
        }
        if (result == CloseResult::Kept)
            keptDraft = true;
    }
    // No discards take effect until the entire close request succeeds.
    try {
        writeSession(nullptr);
    } catch (const Problem &error) {
        const auto explanation =
            QCoreApplication::translate("Window", "Could not save the tab list. %1\n\n"
                                                  "If you quit now, you may need to reopen some "
                                                  "files manually. Private drafts remain on disk.")
                .arg(error.message);
        if (ask(this, Prompt::Session, explanation) != QuitWithoutTabs)
            return;
    }
    event->accept();
}
