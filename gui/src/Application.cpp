#include "Application.h"

#include "AlbumArtController.h"
#include "EditPanelController.h"
#include "LyricsController.h"
#include "UndoCommands.h"
#include "musictagsettings.h"

#include <KLocalizedString>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QKeyEvent>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>

namespace MusicTag {

Application *Application::s_instance = nullptr;

namespace {
/// Mirrors MusicTag.Core.Models.SeparatorNormalization.Normalize: ";"-separated -> ", ".
QString normalizeSeparatorValue(const QString &value)
{
    if (value.isEmpty() || !value.contains(QLatin1Char(';')))
        return value;
    QStringList parts;
    for (const QString &p : value.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString t = p.trimmed();
        if (!t.isEmpty())
            parts << t;
    }
    return parts.join(QStringLiteral(", "));
}

// Kept in sync with packaging/fedora/org.kde.musictag.servicemenu.desktop. Written verbatim
// to the per-user servicemenu dir by the "File manager integration" toggle so the feature
// works from a plain `cmake --build` too, not only from the installed RPM.
const char *const kServiceMenu = R"([Desktop Entry]
Type=Service
MimeType=inode/directory;audio/mpeg;audio/mp4;audio/flac;audio/ogg;audio/x-wav;audio/x-ms-wma;audio/x-ape;audio/x-wavpack;audio/x-matroska;
Actions=openMusicTag;

[Desktop Action openMusicTag]
Name=Edit Tags with MusicTag
Icon=org.kde.musictag
Exec=musictag %U
)";

QString userServiceMenuPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/kio/servicemenus/org.kde.musictag.desktop");
}

QString resolveCoreHost()
{
    const QString env = qEnvironmentVariable("MUSICTAG_CORE_HOST");
    if (!env.isEmpty() && QFileInfo::exists(env))
        return env;

    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
#ifdef MUSICTAG_CORE_HOST_PATH
        QStringLiteral(MUSICTAG_CORE_HOST_PATH),
#endif
        appDir + QStringLiteral("/../lib64/musictag/core-host/musictag-core"),
        appDir + QStringLiteral("/../lib/musictag/core-host/musictag-core"),
        appDir + QStringLiteral("/../core-host/bin/Release/net8.0/musictag-core"),
        appDir + QStringLiteral("/../../core-host/bin/Release/net8.0/musictag-core"),
        appDir + QStringLiteral("/musictag-core"),
    };
    for (const QString &c : candidates)
        if (QFileInfo::exists(c))
            return QDir(c).absolutePath();

    return QStandardPaths::findExecutable(QStringLiteral("musictag-core"));
}
} // namespace

Application::Application(QObject *parent)
    : QObject(parent)
    , m_client(new CoreHostClient(this))
    , m_model(new FileTableModel(this))
    , m_columns(new ColumnController(m_model, this))
    , m_undo(new QUndoStack(this))
{
    s_instance = this;
    m_editPanel = new EditPanelController(this, m_model, this);
    m_albumArt = new AlbumArtController(this, m_model, this);
    m_lyrics = new LyricsController(this, this);

    m_model->onFieldEdit = [this](int row, FileTableModel::Column col, const QVariant &v) {
        commitField({row}, col, v);
    };
    m_model->onRenameRequested = [this](int row, const QString &name) { requestRename(row, name); };

    connect(m_undo, &QUndoStack::indexChanged, this, [this] {
        Q_EMIT undoStateChanged();
        Q_EMIT dirtyCountChanged();
        scheduleAutoSave();
    });
    connect(m_model, &FileTableModel::rowDirtyChanged, this, [this] { Q_EMIT dirtyCountChanged(); });

    auto *inFlight = new QSet<QString>;
    connect(m_albumArt, &AlbumArtController::needsDiskArt, this, [this, inFlight](const QString &path) {
        if (inFlight->contains(path))
            return;
        inFlight->insert(path);
        m_client->call(QStringLiteral("readFile"), {{QStringLiteral("path"), path}},
                       [this, inFlight, path](const QJsonValue &result, const RpcError &error) {
            inFlight->remove(path);
            QByteArray bytes;
            if (!error.isError()) {
                const QJsonArray art = result.toObject().value(QStringLiteral("art")).toArray();
                if (!art.isEmpty())
                    bytes = QByteArray::fromBase64(
                        art.first().toObject().value(QStringLiteral("dataBase64")).toString().toLatin1());
            }
            m_albumArt->noteDiskArt(path, bytes);
        });
    });

    connect(MusicTagSettings::self(), &MusicTagSettings::FileManagerIntegrationChanged,
            this, &Application::applyFileManagerIntegration);

    if (qApp)
        qApp->installEventFilter(this);
}

bool Application::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            m_enterPressed = true;
            // The commit that TableView triggers off this key runs synchronously before the
            // event loop turns again, so clearing on the next tick is safe.
            QTimer::singleShot(0, this, [this] { m_enterPressed = false; });
        }
    }
    return QObject::eventFilter(watched, event);
}

bool Application::consumeEnterPressed()
{
    const bool v = m_enterPressed;
    m_enterPressed = false;
    return v;
}

Application::~Application()
{
    if (s_instance == this)
        s_instance = nullptr;
}

void Application::startHelper()
{
    const QString host = resolveCoreHost();
    if (host.isEmpty()) {
        setStatus(i18n("Could not find the musictag-core helper."));
        qWarning("musictag: could not locate the musictag-core helper");
        Q_EMIT helperReadyChanged(false);
        return;
    }
    qInfo("musictag: starting helper %s", qUtf8Printable(host));
    m_client->start(host);
    const bool ready = m_client->isRunning();
    if (!ready) {
        setStatus(i18n("The musictag-core helper failed to start."));
        qWarning("musictag: musictag-core failed to start");
    }
    Q_EMIT helperReadyChanged(ready);

    applyFileManagerIntegration(); // reconcile the on-disk state with the setting at startup
}

void Application::applyFileManagerIntegration()
{
    const bool wanted = MusicTagSettings::fileManagerIntegration();
    const QString path = userServiceMenuPath();
    const bool present = QFileInfo::exists(path);
    if (wanted == present)
        return;

    if (wanted) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(kServiceMenu);
            f.close();
        } else {
            setStatus(i18n("Could not add the Dolphin menu entry."));
            return;
        }
    } else {
        QFile::remove(path);
    }

    // Rebuild KDE's service cache so Dolphin picks up the change without a re-login.
    QProcess::startDetached(QStringLiteral("kbuildsycoca6"), {QStringLiteral("--noincremental")});
}

int Application::dirtyCount() const
{
    int n = 0;
    for (int i = 0; i < m_model->rowCount(); ++i)
        if (m_model->row(i).dirty())
            ++n;
    return n;
}

void Application::openFolder(const QUrl &folder)
{
    const QString path = folder.isLocalFile() ? folder.toLocalFile() : folder.toString();
    if (!path.isEmpty())
        loadFolder(path);
}

void Application::refresh()
{
    if (!m_currentFolder.isEmpty())
        loadFolder(m_currentFolder);
}

void Application::loadFolder(const QString &path)
{
    setBusy(true);
    m_undo->clear();
    m_client->call(QStringLiteral("scanFolder"), {{QStringLiteral("path"), path}},
                   [this, path](const QJsonValue &result, const RpcError &error) {
        setBusy(false);
        if (error.isError()) {
            Q_EMIT scanFailed(error.message);
            setStatus(i18n("Couldn't open %1: %2", path, error.message));
            return;
        }
        const QJsonArray files = result.toObject().value(QStringLiteral("files")).toArray();
        QList<FileTableModel::Row> rows;
        rows.reserve(files.size());
        for (const QJsonValue &fv : files) {
            const QJsonObject fo = fv.toObject();
            FileTableModel::Row r;
            r.path = fo.value(QStringLiteral("path")).toString();
            r.fileName = fo.value(QStringLiteral("fileName")).toString();
            r.original = TagSet::fromJson(fo.value(QStringLiteral("tags")).toObject());
            r.pending = r.original;
            r.audio = AudioInfo::fromJson(fo.value(QStringLiteral("audio")).toObject());
            rows.append(std::move(r));
        }
        qInfo("musictag: scanFolder(%s) -> %lld rows", qUtf8Printable(path), qint64(rows.size()));
        m_model->setRows(std::move(rows));
        m_currentFolder = path;
        Q_EMIT currentFolderChanged();
        Q_EMIT dirtyCountChanged();
        setSelection({});
        MusicTagSettings::setLastFolder(path);
        MusicTagSettings::self()->save();
        setStatus(i18np("%1 file", "%1 files", int(rows.size())));
    });
}

void Application::commitField(const QList<int> &rows, FileTableModel::Column column, const QVariant &value)
{
    QList<FieldEditCommand::RowEdit> edits;
    for (int row : rows) {
        if (row < 0 || row >= m_model->rowCount())
            continue;
        const TagSet before = m_model->row(row).pending;
        TagSet after = before;
        const QString field = FileTableModel::fieldForTagColumn(column);
        const QString s = value.toString();
        const std::optional<int> n = value.isValid() && value.metaType().id() != QMetaType::QString
            ? std::optional<int>(value.toInt())
            : (s.isEmpty() ? std::nullopt : std::optional<int>(s.toInt()));
        if (field == QLatin1String("Title")) after.title = s;
        else if (field == QLatin1String("Artist")) after.artist = s;
        else if (field == QLatin1String("Album")) after.album = s;
        else if (field == QLatin1String("AlbumArtist")) after.albumArtist = s;
        else if (field == QLatin1String("Comment")) after.comment = s;
        else if (field == QLatin1String("Composer")) after.composer = s;
        else if (field == QLatin1String("Genre")) after.genre = s;
        else if (field == QLatin1String("Year")) after.year = n;
        else if (field == QLatin1String("TrackNumber")) after.trackNumber = n;
        else if (field == QLatin1String("DiscNumber")) after.discNumber = n;

        if (after != before)
            edits.append({row, before, after});
    }
    if (edits.isEmpty())
        return;
    m_undo->push(new FieldEditCommand(m_model, FileTableModel::fieldForTagColumn(column), edits));
}

void Application::commitFieldSets(const QString &fieldLabel, const QList<QPair<int, TagSet>> &afters)
{
    QList<FieldEditCommand::RowEdit> edits;
    for (const auto &[row, after] : afters) {
        if (row < 0 || row >= m_model->rowCount())
            continue;
        const TagSet before = m_model->row(row).pending;
        if (after != before)
            edits.append({row, before, after});
    }
    if (!edits.isEmpty())
        m_undo->push(new FieldEditCommand(m_model, fieldLabel, edits));
}

void Application::commitAlbumArt(const QList<int> &rows, FileTableModel::ArtAction action, const QByteArray &bytes)
{
    QList<AlbumArtCommand::RowEdit> edits;
    for (int row : rows) {
        if (row < 0 || row >= m_model->rowCount())
            continue;
        const auto &r = m_model->row(row);
        edits.append({row, r.artAction, r.artBytes, action, bytes});
    }
    if (edits.isEmpty())
        return;
    const QString label = action == FileTableModel::ArtAction::Removed
        ? i18ncp("@action:inmenu undo step", "Remove album art on %1 file",
                 "Remove album art on %1 files", int(edits.size()))
        : i18ncp("@action:inmenu undo step", "Replace album art on %1 file",
                 "Replace album art on %1 files", int(edits.size()));
    m_undo->push(new AlbumArtCommand(m_model, label, edits));
}

void Application::normalizeSeparators()
{
    const QSet<QString> enabled(MusicTagSettings::normalizeSeparatorFields().cbegin(),
                                MusicTagSettings::normalizeSeparatorFields().cend());
    QList<QPair<int, TagSet>> afters;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        const TagSet b = m_model->row(row).pending;
        TagSet a = b;
        if (enabled.contains(QStringLiteral("Title"))) a.title = normalizeSeparatorValue(b.title);
        if (enabled.contains(QStringLiteral("Album"))) a.album = normalizeSeparatorValue(b.album);
        if (enabled.contains(QStringLiteral("Artist"))) a.artist = normalizeSeparatorValue(b.artist);
        if (enabled.contains(QStringLiteral("AlbumArtist"))) a.albumArtist = normalizeSeparatorValue(b.albumArtist);
        if (enabled.contains(QStringLiteral("Comment"))) a.comment = normalizeSeparatorValue(b.comment);
        if (enabled.contains(QStringLiteral("Composer"))) a.composer = normalizeSeparatorValue(b.composer);
        if (enabled.contains(QStringLiteral("Genre"))) a.genre = normalizeSeparatorValue(b.genre);
        if (a != b)
            afters.append({row, a});
    }
    if (afters.isEmpty()) {
        setStatus(i18n("Nothing to normalize."));
        return;
    }
    commitFieldSets(i18nc("@action:inmenu undo step", "Normalize separators"), afters);
}

void Application::setSelection(const QList<int> &rows)
{
    // `rows` are indices into m_columns->model() (what QML's ItemSelectionModel operates on),
    // i.e. sorted-proxy rows; map to source rows before touching m_model directly.
    QList<int> sourceRows;
    sourceRows.reserve(rows.size());
    for (int row : rows)
        sourceRows.append(m_columns->sourceRowForProxyRow(row));

    m_selection = sourceRows;
    m_editPanel->setSelection(sourceRows);
    m_albumArt->setSelection(sourceRows);
    Q_EMIT selectionChanged(sourceRows);
}

void Application::requestRename(int row, const QString &newName)
{
    if (row < 0 || row >= m_model->rowCount())
        return;
    const QString before = m_model->row(row).fileName;
    if (newName.trimmed().isEmpty() || newName == before)
        return;

    const QString path = m_model->row(row).path;
    const auto res = m_client->callSync(QStringLiteral("renameFile"),
                                        {{QStringLiteral("path"), path}, {QStringLiteral("newName"), newName}});
    if (res.error.isError() || !res.result.toObject().value(QStringLiteral("ok")).toBool()) {
        const QString msg = res.error.isError() ? res.error.message
                                                : res.result.toObject().value(QStringLiteral("error")).toString();
        Q_EMIT renameFailed(msg);
        return;
    }
    const QString newPath = res.result.toObject().value(QStringLiteral("newPath")).toString();
    m_model->applyRename(row, newName, newPath);

    auto fn = [this](int r, const QString &toName) -> QString {
        const QString p = m_model->row(r).path;
        const auto rr = m_client->callSync(QStringLiteral("renameFile"),
                                           {{QStringLiteral("path"), p}, {QStringLiteral("newName"), toName}});
        if (rr.error.isError() || !rr.result.toObject().value(QStringLiteral("ok")).toBool()) {
            const QString msg = rr.error.isError() ? rr.error.message
                                                    : rr.result.toObject().value(QStringLiteral("error")).toString();
            Q_EMIT renameFailed(msg); // this undo/redo step failed; the command drops itself
            return {};
        }
        return rr.result.toObject().value(QStringLiteral("newPath")).toString();
    };
    m_undo->push(new RenameCommand(m_model, fn, row, before, newName));
}

void Application::scheduleAutoSave()
{
    if (m_autoSaveQueued)
        return;
    m_autoSaveQueued = true;
    QMetaObject::invokeMethod(this, &Application::doAutoSave, Qt::QueuedConnection);
}

void Application::saveAll()
{
    doAutoSave();
}

void Application::doAutoSave()
{
    m_autoSaveQueued = false;

    QJsonArray items;
    QList<int> savedRows;
    for (int row = 0; row < m_model->rowCount(); ++row) {
        const auto &r = m_model->row(row);
        if (!r.dirty())
            continue;
        QJsonObject item{{QStringLiteral("path"), r.path}, {QStringLiteral("tags"), r.pending.toJson()}};
        QJsonObject art;
        switch (r.artAction) {
        case FileTableModel::ArtAction::Removed:
            art.insert(QStringLiteral("action"), QStringLiteral("removed"));
            break;
        case FileTableModel::ArtAction::Replaced:
            art.insert(QStringLiteral("action"), QStringLiteral("replaced"));
            art.insert(QStringLiteral("dataBase64"), QString::fromLatin1(r.artBytes.toBase64()));
            break;
        case FileTableModel::ArtAction::Unchanged:
            art.insert(QStringLiteral("action"), QStringLiteral("unchanged"));
            break;
        }
        item.insert(QStringLiteral("albumArt"), art);
        items.append(item);
        savedRows.append(row);
    }
    if (items.isEmpty())
        return;

    setBusy(true);
    m_client->call(QStringLiteral("saveFiles"), {{QStringLiteral("items"), items}},
                   [this, savedRows](const QJsonValue &result, const RpcError &error) {
        setBusy(false);
        if (error.isError()) {
            Q_EMIT saveFailed(error.message);
            return;
        }
        const QJsonArray results = result.toObject().value(QStringLiteral("results")).toArray();
        QStringList failures;
        for (const QJsonValue &rv : results) {
            const QJsonObject ro = rv.toObject();
            const int row = m_model->rowForPath(ro.value(QStringLiteral("path")).toString());
            if (ro.value(QStringLiteral("ok")).toBool()) {
                if (row >= 0)
                    m_model->markSaved(row);
            } else {
                failures << QStringLiteral("%1: %2")
                                .arg(QFileInfo(ro.value(QStringLiteral("path")).toString()).fileName(),
                                     ro.value(QStringLiteral("error")).toString());
            }
        }
        Q_EMIT dirtyCountChanged();
        if (!failures.isEmpty())
            Q_EMIT saveFailed(failures.join(QLatin1Char('\n')));
        else
            setStatus(i18n("Saved."));
    });
}

void Application::setStatus(const QString &message)
{
    m_statusMessage = message;
    Q_EMIT statusMessageChanged();
}

void Application::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    Q_EMIT busyChanged();
}

} // namespace MusicTag
