#include "storage.h"
#include <QCoreApplication>
#include <QFile>
#include <cstdio>

// Called only by the isolated document portal test with three disposable exports.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 4)
        return 1;
    const auto file = app.arguments().at(1);
    const auto copy = app.arguments().at(2);
    try {
        const auto protectedPath = app.arguments().at(3);
        const auto guarded = readFile(protectedPath);
        try {
            store(protectedPath, guarded, "Overwrite");
            return 1;
        } catch (const Problem &problem) {
            if (!problem.message.contains("special metadata"))
                throw;
        }
        const auto original = readFile(file);
        if (original.bytes != "# Test\n" || QFile::exists(copy))
            return 1;
        const auto first = store(file, original, "# Edit\n");
        const auto second = store(file, first, "# Second edit\n");
        const auto saved = store(copy, {}, second.bytes);
        const auto changed = store(copy, saved, "# Copy\n");
        if (readFile(copy) != changed || readFile(file) != second)
            return 1;
    } catch (const Problem &error) {
        std::fprintf(stderr, "%s\n", qPrintable(error.message));
        return 1;
    }
}
