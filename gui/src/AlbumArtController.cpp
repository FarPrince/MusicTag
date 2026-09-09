#include "AlbumArtController.h"

#include "Application.h"

#include <KLocalizedString>
#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QMimeDatabase>

namespace MusicTag {

namespace {
QString sniffMime(const QByteArray &b)
{
    if (b.size() >= 3 && quint8(b[0]) == 0xFF && quint8(b[1]) == 0xD8 && quint8(b[2]) == 0xFF)
        return QStringLiteral("image/jpeg");
    if (b.size() >= 8 && quint8(b[0]) == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G')
        return QStringLiteral("image/png");
    if (b.size() >= 4 && b[0] == 'G' && b[1] == 'I' && b[2] == 'F' && b[3] == '8')
        return QStringLiteral("image/gif");
    if (b.size() >= 2 && b[0] == 'B' && b[1] == 'M')
        return QStringLiteral("image/bmp");
    if (b.size() >= 12 && b.left(4) == "RIFF" && b.mid(8, 4) == "WEBP")
        return QStringLiteral("image/webp");
    return QStringLiteral("application/octet-stream");
}

QString extForMime(const QString &mime)
{
    const auto ext = QMimeDatabase().mimeTypeForName(mime).preferredSuffix();
    return ext.isEmpty() ? QStringLiteral("png") : ext;
}
} // namespace

AlbumArtController::AlbumArtController(Application *app, FileTableModel *model, QObject *parent)
    : QObject(parent)
    , m_app(app)
    , m_model(model)
{
    connect(model, &FileTableModel::rowDirtyChanged, this, [this](int row) {
        if (m_rows.contains(row))
            refresh();
    });
}

void AlbumArtController::setSelection(const QList<int> &rows)
{
    m_rows = rows;
    refresh();
}

void AlbumArtController::noteDiskArt(const QString &path, const QByteArray &bytes)
{
    m_diskArt.insert(path, bytes);
    refresh();
}

QByteArray AlbumArtController::effectiveArt(const FileTableModel::Row &r, bool &known) const
{
    known = true;
    switch (r.artAction) {
    case FileTableModel::ArtAction::Replaced:
        return r.artBytes;
    case FileTableModel::ArtAction::Removed:
        return {};
    case FileTableModel::ArtAction::Unchanged:
        if (m_diskArt.contains(r.path))
            return m_diskArt.value(r.path);
        known = false;
        return {};
    }
    return {};
}

void AlbumArtController::refresh()
{
    m_current.clear();
    m_currentMime.clear();
    m_details.clear();
    m_mixed = false;

    if (m_rows.isEmpty()) {
        Q_EMIT changed();
        return;
    }

    QList<QByteArray> arts;
    for (int row : std::as_const(m_rows)) {
        bool known = false;
        const QByteArray a = effectiveArt(m_model->row(row), known);
        if (!known) {
            Q_EMIT needsDiskArt(m_model->row(row).path);
            Q_EMIT changed();
            return; // recompute once the disk art lands
        }
        arts.append(a);
    }

    const QByteArray first = arts.first();
    for (const QByteArray &a : std::as_const(arts)) {
        if (a != first) {
            m_mixed = true;
            Q_EMIT changed();
            return;
        }
    }

    m_current = first;
    if (!m_current.isEmpty()) {
        m_currentMime = sniffMime(m_current);
        QBuffer buf;
        buf.setData(m_current);
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf);
        const QSize sz = reader.size();
        const QString sizeLabel = m_current.size() >= 1024 * 1024
            ? QStringLiteral("%1 MB").arg(m_current.size() / 1048576.0, 0, 'f', 1)
            : QStringLiteral("%1 KB").arg(m_current.size() / 1024.0, 0, 'f', 1);
        m_details = sz.isValid()
            ? QStringLiteral("%1 · %2×%3 · %4").arg(m_currentMime.section(QLatin1Char('/'), 1).toUpper())
                  .arg(sz.width()).arg(sz.height()).arg(sizeLabel)
            : QStringLiteral("%1 · %2").arg(m_currentMime.section(QLatin1Char('/'), 1).toUpper(), sizeLabel);
    }
    Q_EMIT changed();
}

QString AlbumArtController::imageDataUri() const
{
    if (m_current.isEmpty())
        return {};
    return QStringLiteral("data:%1;base64,%2").arg(m_currentMime, QString::fromLatin1(m_current.toBase64()));
}

void AlbumArtController::applyReplace(const QByteArray &bytes)
{
    if (bytes.isEmpty() || m_rows.isEmpty())
        return;
    m_app->commitAlbumArt(m_rows, FileTableModel::ArtAction::Replaced, bytes);
}

void AlbumArtController::replaceFromFile(const QUrl &file)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    applyReplace(f.readAll());
}

void AlbumArtController::removeArt()
{
    if (m_rows.isEmpty())
        return;
    m_app->commitAlbumArt(m_rows, FileTableModel::ArtAction::Removed, {});
}

void AlbumArtController::pasteFromClipboard()
{
    const QImage img = QGuiApplication::clipboard()->image();
    if (img.isNull())
        return;
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    applyReplace(out);
}

void AlbumArtController::copyToClipboard()
{
    if (m_current.isEmpty())
        return;
    QImage img;
    img.loadFromData(m_current);
    if (!img.isNull())
        QGuiApplication::clipboard()->setImage(img);
}

void AlbumArtController::extractToFile(const QUrl &file)
{
    if (m_current.isEmpty())
        return;
    QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (QFileInfo(path).suffix().isEmpty())
        path += QLatin1Char('.') + extForMime(m_currentMime);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(m_current);
}

} // namespace MusicTag
