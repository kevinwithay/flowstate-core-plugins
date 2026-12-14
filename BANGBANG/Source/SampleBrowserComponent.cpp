#include "SampleBrowserComponent.h"

namespace
{
    bool isAudioFile (const juce::File& file)
    {
        const auto ext = file.getFileExtension().toLowerCase();
        return ext == ".wav"  || ext == ".aiff" || ext == ".aif"
            || ext == ".flac" || ext == ".ogg"  || ext == ".mp3";
    }

    void collectChildren (const juce::File& dir,
                          juce::Array<juce::File>& subdirs,
                          juce::Array<juce::File>& audioFiles)
    {
        juce::DirectoryIterator iter (dir, false, "*", juce::File::findFilesAndDirectories);
        while (iter.next())
        {
            const auto f = iter.getFile();
            if (f.isHidden())
                continue;

            if (f.isDirectory())
                subdirs.add (f);
            else if (isAudioFile (f))
                audioFiles.add (f);
        }

        const auto byName = [] (const juce::File& a, const juce::File& b)
        {
            return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
        };
        std::sort (subdirs.begin(),     subdirs.end(),     byName);
        std::sort (audioFiles.begin(),  audioFiles.end(),  byName);
    }
}

// ---------------------------------------------------------------------------
// Invisible container that holds the registered root folders
// ---------------------------------------------------------------------------
class SampleBrowserComponent::RootItem : public juce::TreeViewItem
{
public:
    bool mightContainSubItems() override        { return true; }
    void paintItem (juce::Graphics&, int, int) override {}
    int getItemHeight() const override          { return 4; }
};

// ---------------------------------------------------------------------------
// An audio file leaf - clicking loads it
// ---------------------------------------------------------------------------
class SampleBrowserComponent::FileItem : public juce::TreeViewItem
{
public:
    FileItem (SampleBrowserComponent& browser, const juce::File& f)
        : owner (browser), file (f) {}

    bool mightContainSubItems() override { return false; }
    int getItemHeight() const override   { return 21; }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        const bool current = owner.isCurrentFile (file);

        g.setColour (current           ? juce::Colour (0xffbef23c)
                     : isSelected()    ? juce::Colours::white
                                       : juce::Colour (0xffe6efec));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (file.getFileName(), 14, 0, width - 14, height,
                    juce::Justification::centredLeft);
    }

    void itemClicked (const juce::MouseEvent&) override
    {
        owner.requestLoad (file);
    }

    void itemSelectionChanged (bool) override
    {
        owner.selectionChanged();
    }

private:
    SampleBrowserComponent& owner;
    juce::File file;
};

// ---------------------------------------------------------------------------
// A directory (root or sub-folder)
// ---------------------------------------------------------------------------
class SampleBrowserComponent::FolderItem : public juce::TreeViewItem
{
public:
    FolderItem (SampleBrowserComponent& browser, const juce::File& folder, bool rootFlag)
        : owner (browser), dir (folder), isRoot (rootFlag)
    {
        juce::Array<juce::File> subdirs, files;
        collectChildren (dir, subdirs, files);
        hasChildren = (subdirs.size() + files.size()) > 0;
    }

    bool mightContainSubItems() override { return hasChildren; }
    int getItemHeight() const override   { return 21; }

    void itemOpennessChanged (bool isNowOpen) override
    {
        clearSubItems();
        if (! isNowOpen)
            return;

        juce::Array<juce::File> subdirs, files;
        collectChildren (dir, subdirs, files);

        for (const auto& d : subdirs)
            addSubItem (new FolderItem (owner, d, false));
        for (const auto& f : files)
            addSubItem (new FileItem (owner, f));

        hasChildren = (subdirs.size() + files.size()) > 0;
    }

    void paintItem (juce::Graphics& g, int width, int height) override
    {
        g.setColour (isSelected() ? juce::Colours::white
                                  : juce::Colour (0xff8aa0a1));
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        g.drawText (dir.getFileName(), 6, 0, width - 6, height,
                    juce::Justification::centredLeft);
    }

    void itemSelectionChanged (bool) override
    {
        owner.selectionChanged();
    }

    const bool isRoot;
    const juce::File& getFilePath() const { return dir; }

private:
    SampleBrowserComponent& owner;
    juce::File dir;
    bool hasChildren = true;
};

// ---------------------------------------------------------------------------
// Browser component
// ---------------------------------------------------------------------------
SampleBrowserComponent::SampleBrowserComponent()
{
    rootItem = std::make_unique<RootItem>();
    tree.setRootItem (rootItem.get());
    tree.setRootItemVisible (false);
    tree.setIndentSize (14);
    addAndMakeVisible (tree);

    addButton.onClick = [this]
    {
        folderChooser = std::make_unique<juce::FileChooser> (
            "Add a sample folder", juce::File {}, juce::String());

        folderChooser->launchAsync (juce::FileBrowserComponent::openMode
                                        | juce::FileBrowserComponent::canSelectDirectories,
            [this] (const juce::FileChooser& fc)
            {
                const auto folder = fc.getResult();
                if (folder.isDirectory())
                    addRootFolder (folder);
            });
    };
    addAndMakeVisible (addButton);

    removeButton.onClick = [this]
    {
        for (int i = 0; i < tree.getNumSelectedItems(); ++i)
        {
            if (auto* item = dynamic_cast<FolderItem*> (tree.getSelectedItem (i)))
            {
                if (item->isRoot)
                {
                    removeRootFolder (item->getFilePath());
                    return;
                }
            }
        }
    };
    removeButton.setEnabled (false);
    addAndMakeVisible (removeButton);
}

SampleBrowserComponent::~SampleBrowserComponent()
{
    tree.setRootItem (nullptr);
}

void SampleBrowserComponent::setRootFolders (const juce::StringArray& folders)
{
    if (folders == roots)
        return;

    roots = folders;
    refreshRoots();
}

void SampleBrowserComponent::addRootFolder (const juce::File& folder)
{
    const auto path = folder.getFullPathName();
    if (roots.contains (path))
        return;

    roots.add (path);
    refreshRoots();

    if (onRootsChanged)
        onRootsChanged();
}

void SampleBrowserComponent::removeRootFolder (const juce::File& folder)
{
    roots.removeString (folder.getFullPathName());
    refreshRoots();

    if (onRootsChanged)
        onRootsChanged();
}

void SampleBrowserComponent::refreshRoots()
{
    rootItem->clearSubItems();

    for (const auto& root : roots)
    {
        const juce::File dir (root);
        if (dir.isDirectory())
            rootItem->addSubItem (new FolderItem (*this, dir, true));
    }

    updateRemoveButton();
}

void SampleBrowserComponent::setCurrentFile (const juce::String& fullPath)
{
    if (fullPath == currentPath)
        return;

    currentPath = fullPath;
    tree.repaint();
}

bool SampleBrowserComponent::isCurrentFile (const juce::File& file) const
{
    return currentPath.isNotEmpty() && file.getFullPathName() == currentPath;
}

void SampleBrowserComponent::requestLoad (const juce::File& file)
{
    if (onFileSelected)
        onFileSelected (file);
}

void SampleBrowserComponent::selectionChanged()
{
    updateRemoveButton();
}

void SampleBrowserComponent::updateRemoveButton()
{
    bool rootSelected = false;

    for (int i = 0; i < tree.getNumSelectedItems(); ++i)
    {
        if (auto* item = dynamic_cast<FolderItem*> (tree.getSelectedItem (i)))
            rootSelected = rootSelected || item->isRoot;
    }

    removeButton.setEnabled (rootSelected);
}

void SampleBrowserComponent::resized()
{
    auto area = getLocalBounds().reduced (8);

    area.removeFromTop (18); // title painted separately

    auto buttons = area.removeFromTop (24);
    removeButton.setBounds (buttons.removeFromRight (64));
    buttons.removeFromRight (4);
    addButton.setBounds (buttons);

    area.removeFromTop (6);
    tree.setBounds (area);
}

void SampleBrowserComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    g.setColour (juce::Colour (0xff0a1416));
    g.fillRect (bounds);

    // Left divider
    g.setColour (juce::Colour (0xff1b2b2d));
    g.fillRect (bounds.getX(), bounds.getY(), 1, bounds.getHeight());

    auto titleArea = bounds.reduced (8, 0);
    titleArea.removeFromTop (4);

    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("SAMPLE LIBRARY", titleArea.removeFromTop (14),
                juce::Justification::centredLeft, false);

    if (roots.isEmpty())
    {
        g.setColour (juce::Colours::whitesmoke.withAlpha (0.30f));
        g.drawText ("Click \"+ Add Folder\"\nto browse your samples",
                    getLocalBounds().reduced (16),
                    juce::Justification::centred, false);
    }
}
