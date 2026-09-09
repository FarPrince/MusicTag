#include "EditPanelController.h"

#include "Application.h"

#include <KLocalizedString>
#include <QLocale>

namespace MusicTag {

namespace {
QString techSummary(const FileTableModel::Row &r)
{
    const AudioInfo &a = r.audio;
    const qint64 sec = a.durationMs / 1000;
    const QString dur = QStringLiteral("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QLatin1Char('0'));
    const QString size = a.fileSizeBytes >= 1024 * 1024
        ? QStringLiteral("%1 MB").arg(a.fileSizeBytes / 1048576.0, 0, 'f', 1)
        : QStringLiteral("%1 KB").arg(a.fileSizeBytes / 1024.0, 0, 'f', 1);
    return i18n("Codec: %1\nBitrate: %2 kbps (%3)\nSample rate: %4 Hz\nChannels: %5\n"
                "Length: %6\nSize: %7\nTag formats: %8",
                a.codec, a.bitrateKbps, a.isVbr ? QStringLiteral("VBR") : QStringLiteral("CBR"),
                QLocale().toString(a.sampleRateHz), a.channels ? QString::number(a.channels) : i18n("Unknown"),
                dur, size, a.tagFormatsPresent.isEmpty() ? i18n("None") : a.tagFormatsPresent);
}
} // namespace

EditPanelController::EditPanelController(Application *app, FileTableModel *model, QObject *parent)
    : QObject(parent)
    , m_app(app)
    , m_model(model)
{
    connect(model, &FileTableModel::rowDirtyChanged, this, [this](int row) {
        if (m_rows.contains(row))
            refresh();
    });
}

void EditPanelController::setSelection(const QList<int> &rows)
{
    m_rows = rows;
    refresh();
}

void EditPanelController::refresh()
{
    auto mix = [this](std::function<QString(const FileTableModel::Row &)> pick, QString &out, bool &mixed) {
        out.clear();
        mixed = false;
        if (m_rows.isEmpty())
            return;
        const QString first = pick(m_model->row(m_rows.first()));
        for (int i = 1; i < m_rows.size(); ++i) {
            if (pick(m_model->row(m_rows.at(i))) != first) {
                mixed = true;
                return;
            }
        }
        out = first;
    };

    auto s = [](const QString &v) { return [v](const FileTableModel::Row &) { return v; }; };
    Q_UNUSED(s)

    mix([](const FileTableModel::Row &r) { return r.pending.title; }, m_title, m_titleMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.artist; }, m_artist, m_artistMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.album; }, m_album, m_albumMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.albumArtist; }, m_albumArtist, m_albumArtistMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.comment; }, m_comment, m_commentMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.composer; }, m_composer, m_composerMixed);
    mix([](const FileTableModel::Row &r) { return r.pending.genre; }, m_genre, m_genreMixed);

    auto numStr = [](std::optional<int> n) { return n ? QString::number(*n) : QString(); };
    mix([&](const FileTableModel::Row &r) { return numStr(r.pending.year); }, m_year, m_yearMixed);
    mix([&](const FileTableModel::Row &r) { return numStr(r.pending.trackNumber); }, m_trackNumber, m_trackNumberMixed);
    mix([&](const FileTableModel::Row &r) { return numStr(r.pending.discNumber); }, m_discNumber, m_discNumberMixed);

    m_techInfo = m_rows.size() == 1 ? techSummary(m_model->row(m_rows.first())) : QString();

    Q_EMIT changed();
}

void EditPanelController::commit(const QString &field, const QString &value)
{
    if (m_rows.isEmpty())
        return;
    const FileTableModel::Column col = FileTableModel::tagColumnForField(field);
    if (col == FileTableModel::ColumnCount)
        return;

    QVariant v;
    if (col == FileTableModel::YearCol || col == FileTableModel::TrackNumberCol
        || col == FileTableModel::DiscNumberCol) {
        bool ok = false;
        const int n = value.trimmed().toInt(&ok);
        v = (ok && n != 0) ? QVariant(n) : QVariant();
    } else {
        v = value;
    }
    m_app->commitField(m_rows, col, v);
}

} // namespace MusicTag
