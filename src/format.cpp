#include "storage.h"
#include <QObject>
using Codec = QStringConverter;
QString Format::description() const {
    const QString eol = newline == "\n" ? "LF" : newline == "\r" ? "CR" : "CRLF";
    return eol + "   ·   " + Codec::nameForEncoding(codec) + (bom ? " BOM" : "");
}
static QByteArray marker(const Format &fmt) {
    if (!fmt.bom)
        return {};
    if (fmt.codec == Codec::Utf16LE)
        return QByteArray::fromHex("fffe");
    if (fmt.codec == Codec::Utf16BE)
        return QByteArray::fromHex("feff");
    return QByteArray::fromHex("efbbbf");
}
QByteArray encode(QString text, const Format &format) {
    if (text.contains(QChar::Null) || !text.isValidUtf16())
        throw Problem{QObject::tr("This text contains invalid characters. Check the pasted text.")};
    if (format.newline != "\n")
        text.replace("\n", format.newline);
    QStringEncoder encoder(format.codec, Codec::Flag::Stateless);
    const QByteArray body = encoder(text);
    return marker(format) + body;
}

Text decode(const QByteArray &bytes) {
    Format fmt;
    if (bytes.startsWith("\xEF\xBB\xBF"))
        fmt.bom = true;
    if (bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff")) {
        fmt.bom = true;
        fmt.codec = bytes.startsWith("\xff") ? Codec::Utf16LE : Codec::Utf16BE;
    }
    QStringDecoder decoder(fmt.codec, Codec::Flag::Stateless | Codec::Flag::ConvertInitialBom);
    QString text = decoder(QByteArrayView(bytes).sliced(marker(fmt).size()));
    if (decoder.hasError() || text.contains(QChar::ParagraphSeparator) ||
        text.contains(QChar::Null))
        throw Problem{QObject::tr("Unsupported text. Use UTF-8 or UTF-16 with a byte order mark "
                                  "and standard line breaks.")};
    if (text.contains('\r')) {
        fmt.newline = text.contains("\r\n") ? "\r\n" : "\r";
        text.replace(fmt.newline, "\n");
    }
    // A lone CR can survive CRLF normalization and still re-encode identically.
    if (text.contains('\r') || encode(text, fmt) != bytes)
        throw Problem{QObject::tr(
            "Mixed line endings or unsupported encoding. Convert a copy before editing.")};
    return {text, fmt};
}
