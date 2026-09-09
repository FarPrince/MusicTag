using CommunityToolkit.Mvvm.ComponentModel;

namespace MusicTag.Core.Models;

/// <summary>
/// Derives from <see cref="ObservableObject"/> (from CommunityToolkit.Mvvm, which has no
/// UI-framework dependency) rather than a plain POCO so a front-end's grid/edit-panel layer
/// can react to dirty-state changes without Core taking on a UI-framework reference.
/// </summary>
public sealed class AudioFile : ObservableObject
{
    private TagFieldSet _pendingFields;
    private AlbumArtEdit _pendingAlbumArt = AlbumArtEdit.Unchanged;

    public AudioFile(string directoryPath, string fileName, TagFieldSet originalFields, ExtendedAudioInfo extendedInfo)
    {
        DirectoryPath = directoryPath;
        FileName = fileName;
        OriginalFields = originalFields;
        _pendingFields = originalFields;
        ExtendedInfo = extendedInfo;
    }

    public string DirectoryPath { get; }

    /// <summary>Committed immediately on rename (no "Pending" variant) — filename edits
    /// hit disk right away rather than staging until Save, per the app's design.</summary>
    public string FileName { get; private set; }

    public TagFieldSet OriginalFields { get; private set; }

    /// <summary>
    /// M2 addition (implementation detail only, not a shape change): backed by a field
    /// instead of a plain auto-property so mutating it — e.g. from EditPanelViewModel on
    /// field commit — raises PropertyChanged for both PendingFields and IsDirty. The
    /// grid's dirty-row indicator is a DataTrigger bound to AudioFile.IsDirty (plan
    /// section 5); a plain auto-property would never fire that notification and the
    /// indicator would silently never update.
    /// </summary>
    public TagFieldSet PendingFields
    {
        get => _pendingFields;
        set
        {
            if (SetProperty(ref _pendingFields, value))
            {
                OnPropertyChanged(nameof(IsDirty));
            }
        }
    }

    /// <summary>Same field-backed treatment as <see cref="PendingFields"/> and for the same
    /// reason (IsDirty change notification). Still always Unchanged in M2 — no UI mutates
    /// it until M6 — but SaveAsync/SaveManyAsync already honor it (see AudioFileService).</summary>
    public AlbumArtEdit PendingAlbumArt
    {
        get => _pendingAlbumArt;
        set
        {
            if (SetProperty(ref _pendingAlbumArt, value))
            {
                OnPropertyChanged(nameof(IsDirty));
            }
        }
    }

    public ExtendedAudioInfo ExtendedInfo { get; private set; }

    public string FullPath => Path.Combine(DirectoryPath, FileName);

    public bool IsDirty => PendingFields != OriginalFields || PendingAlbumArt.Action != AlbumArtAction.Unchanged;

    /// <summary>Marks <paramref name="savedFields"/>/<paramref name="savedAlbumArt"/> — the
    /// exact snapshot that was just written to disk, captured by the caller before the save
    /// started — as the new on-disk baseline. Deliberately takes explicit snapshots rather
    /// than re-reading the live <see cref="PendingFields"/>/<see cref="PendingAlbumArt"/>
    /// here: a save runs on a background thread (see AudioFileService.SaveAsync), and if the
    /// user commits a newer edit to this same file while that save is still in flight, the
    /// live properties would already reflect that newer edit by the time this runs. Comparing
    /// against the snapshot instead means a still-unsaved newer edit correctly stays dirty
    /// instead of being silently marked clean (and never actually saved).</summary>
    public void CommitSavedTagEdits(TagFieldSet savedFields, AlbumArtEdit savedAlbumArt)
    {
        OriginalFields = savedFields;
        if (PendingAlbumArt == savedAlbumArt)
        {
            PendingAlbumArt = AlbumArtEdit.Unchanged;
        }

        OnPropertyChanged(nameof(IsDirty));
    }

    public void CommitRename(string newFileName)
    {
        FileName = newFileName;
        OnPropertyChanged(nameof(FileName));
        OnPropertyChanged(nameof(FullPath));
    }
}
