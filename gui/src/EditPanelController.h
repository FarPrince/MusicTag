#pragma once

#include "FileTableModel.h"

#include <QObject>

namespace MusicTag {

class Application;

/// Aggregates the current grid selection into the side edit panel: one editable string per
/// tag field plus a "<mixed>" flag when the selection disagrees. Commit routes back through
/// Application::commitField as one undo step. Mirrors EditPanelViewModel + MixedValue<T>.
class EditPanelController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    Q_PROPERTY(bool multiSelection READ multiSelection NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool techInfoVisible READ techInfoVisible NOTIFY changed)
    Q_PROPERTY(QString techInfo READ techInfo NOTIFY changed)

#define MT_FIELD_PROP(name)                                                                   \
    Q_PROPERTY(QString name READ name NOTIFY changed)                                          \
    Q_PROPERTY(bool name##Mixed READ name##Mixed NOTIFY changed)
    MT_FIELD_PROP(title)
    MT_FIELD_PROP(artist)
    MT_FIELD_PROP(album)
    MT_FIELD_PROP(albumArtist)
    MT_FIELD_PROP(comment)
    MT_FIELD_PROP(composer)
    MT_FIELD_PROP(genre)
    MT_FIELD_PROP(year)
    MT_FIELD_PROP(trackNumber)
    MT_FIELD_PROP(discNumber)
#undef MT_FIELD_PROP

public:
    EditPanelController(Application *app, FileTableModel *model, QObject *parent = nullptr);

    void setSelection(const QList<int> &rows);

    bool enabled() const { return !m_rows.isEmpty(); }
    bool multiSelection() const { return m_rows.size() > 1; }
    int count() const { return int(m_rows.size()); }
    bool techInfoVisible() const { return m_rows.size() == 1; }
    QString techInfo() const { return m_techInfo; }

#define MT_FIELD_ACCESSORS(name)                                                              \
    QString name() const { return m_##name; }                                                \
    bool name##Mixed() const { return m_##name##Mixed; }
    MT_FIELD_ACCESSORS(title)
    MT_FIELD_ACCESSORS(artist)
    MT_FIELD_ACCESSORS(album)
    MT_FIELD_ACCESSORS(albumArtist)
    MT_FIELD_ACCESSORS(comment)
    MT_FIELD_ACCESSORS(composer)
    MT_FIELD_ACCESSORS(genre)
    MT_FIELD_ACCESSORS(year)
    MT_FIELD_ACCESSORS(trackNumber)
    MT_FIELD_ACCESSORS(discNumber)
#undef MT_FIELD_ACCESSORS

    /// `field` is the model field name ("Title", "TrackNumber", ...).
    Q_INVOKABLE void commit(const QString &field, const QString &value);

Q_SIGNALS:
    void changed();

private:
    void refresh();

    Application *m_app;
    FileTableModel *m_model;
    QList<int> m_rows;
    QString m_techInfo;

    QString m_title, m_artist, m_album, m_albumArtist, m_comment, m_composer, m_genre;
    QString m_year, m_trackNumber, m_discNumber;
    bool m_titleMixed = false, m_artistMixed = false, m_albumMixed = false, m_albumArtistMixed = false;
    bool m_commentMixed = false, m_composerMixed = false, m_genreMixed = false;
    bool m_yearMixed = false, m_trackNumberMixed = false, m_discNumberMixed = false;
};

} // namespace MusicTag
