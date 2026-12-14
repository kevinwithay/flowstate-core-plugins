#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Side panel: a file-system style library browser for drum samples.
// Shows user-registered root folders as an expandable tree; clicking an
// audio file loads it via the onFileSelected callback.
class SampleBrowserComponent : public juce::Component
{
public:
    SampleBrowserComponent();
    ~SampleBrowserComponent() override;

    // Root folders are persisted by the processor as part of plugin state.
    void setRootFolders (const juce::StringArray& folders);
    juce::StringArray getRootFolders() const { return roots; }

    // Highlights the currently loaded sample in the tree.
    void setCurrentFile (const juce::String& fullPath);
    bool isCurrentFile (const juce::File& file) const;

    std::function<void (const juce::File&)> onFileSelected;
    std::function<void()> onRootsChanged;

    void resized() override;
    void paint (juce::Graphics& g) override;

    // Called by tree items
    void requestLoad (const juce::File& file);
    void addRootFolder (const juce::File& folder);
    void removeRootFolder (const juce::File& folder);
    void selectionChanged();

private:
    class RootItem;
    class FolderItem;
    class FileItem;

    void refreshRoots();
    void updateRemoveButton();

    juce::TreeView tree;
    juce::TextButton addButton   { "+ Add Folder" };
    juce::TextButton removeButton { "Remove" };
    std::unique_ptr<RootItem> rootItem;
    juce::StringArray roots;
    juce::String currentPath;

    std::unique_ptr<juce::FileChooser> folderChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleBrowserComponent)
};
