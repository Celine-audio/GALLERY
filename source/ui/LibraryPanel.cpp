#include "LibraryPanel.h"

#include "Lean.h"
#include <CelineUI/Theme.h>

using namespace Celine;

namespace
{
    constexpr int gap = Ui::Space::cell;
    constexpr int rowHeight = 22;

    /** The heading row: the title and the folder button, over a gutter. */
    constexpr int titleHeight = Ui::Space::sectionHeader;

    /** Choosing a folder: a word, as every action on the page is. */
    constexpr int browseWidth = 74;

    /** One step in from the folder above. Wide enough that the chevrons line up as a
        column somebody can run down, narrow enough that four levels still leave room
        for a cabinet's name in a panel this width. */
    constexpr int indentWidth = 13;

    /** Room for a chevron at the head of every row, whether or not that row has one --
        a file whose name started where its folder's arrow did would read as a folder
        somebody had forgotten to draw the arrow on. */
    constexpr int chevronWidth = 14;

    /** A library is somebody's cabinet folder, not their home directory, and both of
        these exist so that pointing this at the wrong thing costs a moment rather than
        a hang. Neither is reachable by a folder anybody would actually choose. */
    constexpr int maximumDepth = 6;
    constexpr int maximumEntries = 6000;

    /** The formats the loader reads, written the way juce::File asks for them. Kept
        beside the strip's own copy of the question rather than shared, because the two
        ask it about different things: this one decides what appears in a list, that one
        decides what a drop is allowed to be. */
    const juce::String audioExtensions { "*.wav;*.aiff;*.aif;*.flac;*.ogg;*.mp3" };

    /** The dropdowns' chevron, turned: down when the folder is open, pointing at the
        row when it is shut. */
    void drawChevron (juce::Graphics& g, juce::Rectangle<float> box, bool open,
                      juce::Colour colour)
    {
        const auto reach = juce::jmin (box.getWidth(), box.getHeight()) * 0.3f;

        juce::Path chevron;
        chevron.startNewSubPath (-reach, -reach * 0.55f);
        chevron.lineTo (0.0f, reach * 0.55f);
        chevron.lineTo (reach, -reach * 0.55f);

        chevron.applyTransform (
            juce::AffineTransform::rotation (open ? 0.0f : -juce::MathConstants<float>::halfPi)
                .translated (box.getCentre()));

        g.setColour (colour);
        g.strokePath (chevron, juce::PathStrokeType (1.35f));
    }
}

//==============================================================================
LibraryPanel::LibraryPanel()
{
    search.setFont (Ui::medium (8.5f));

    search.setJustification (juce::Justification::centredLeft);

    // The default border and top indent between them push the line about three pixels
    // below the middle of a field this short, and the placeholder with it -- both are
    // laid out inside the indented box rather than the field. Padding is the left
    // indent's job here, so the vertical one is nothing.
    search.setBorder (juce::BorderSize<int> (0));
    search.setIndents (26, 0); // room for the magnifier, drawn over the field
    search.onTextChange = [this] { applyFilter(); };
    addAndMakeVisible (search);

    browse.setTooltip ("Choose a folder of cabinet responses.");
    browse.setWantsKeyboardFocus (false);
    browse.setMouseClickGrabsKeyboardFocus (false);
    browse.onClick = [this] { chooseFolder(); };
    addAndMakeVisible (browse);

    list.setRowHeight (rowHeight);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);

    applyColours();
    list.getViewport()->setScrollBarThickness (8);
    addAndMakeVisible (list);
}

LibraryPanel::~LibraryPanel() = default;

void LibraryPanel::applyColours()
{
    // The search is a field like every other on the page: the control grey, the ink, and
    // the accent behind what is selected in it. The rule round it is the look and feel's.
    search.setColour (juce::TextEditor::backgroundColourId, Theme::phControl());
    search.setColour (juce::TextEditor::textColourId, Theme::phInk());
    search.setColour (juce::TextEditor::highlightColourId, Theme::accent().withAlpha (0.4f));

    // The placeholder's ink is set with its text, so it is put back rather than the
    // folder being read again -- a colour is no reason to touch the disk.
    search.setTextToShowWhenEmpty (folder.isDirectory()
                                       ? "Search in " + folder.getFileName() + "..."
                                       : "Choose a folder...",
                                   Theme::phLabel());
}

//==============================================================================
void LibraryPanel::setFolder (const juce::File& newFolder)
{
    folder = newFolder;
    rescan();
}

void LibraryPanel::rescan()
{
    entries.clear();

    if (folder.isDirectory())
        scan (folder, 0);

    search.setTextToShowWhenEmpty (folder.isDirectory() ? "Search in " + folder.getFileName() + "..."
                                                        : "Choose a folder...",
                                   Theme::phLabel());
    search.setTooltip (folder.isDirectory() ? folder.getFullPathName() : juce::String());

    applyFilter();
}

void LibraryPanel::scan (const juce::File& directory, int depth)
{
    if (depth > maximumDepth || entries.size() >= maximumEntries)
        return;

    // Sorted, because a folder's order on disk is whatever the filesystem feels like
    // and a list that reorders itself between sessions is a list nobody can learn the
    // shape of. Folders before files at each level, the way every other browser does it.
    juce::Array<juce::File> subfolders, found;

    for (const auto& entry : juce::RangedDirectoryIterator (directory, false, "*",
                                                            juce::File::findDirectories))
        subfolders.add (entry.getFile());

    for (const auto& entry : juce::RangedDirectoryIterator (directory, false, audioExtensions,
                                                            juce::File::findFiles))
        found.add (entry.getFile());

    subfolders.sort();
    found.sort();

    for (const auto& child : subfolders)
    {
        entries.add ({ child, depth, true });
        scan (child, depth + 1);
    }

    for (const auto& file : found)
        entries.add ({ file, depth, false });
}

bool LibraryPanel::isExpanded (const juce::File& directory) const
{
    return expanded.contains (directory.getFullPathName());
}

void LibraryPanel::applyFilter()
{
    const auto wanted = search.getText().trim();

    shown.clear();

    if (wanted.isEmpty())
    {
        // Everything down to the first shut folder on each branch. `hidden` is the
        // depth of that folder: rows deeper than it belong to it and are skipped until
        // one comes back at its own level or above.
        auto hidden = -1;

        for (const auto& entry : entries)
        {
            if (hidden >= 0 && entry.depth > hidden)
                continue;

            hidden = -1;

            auto row = entry;
            row.open = entry.isFolder && isExpanded (entry.file);
            shown.add (row);

            if (entry.isFolder && ! row.open)
                hidden = entry.depth;
        }
    }
    else
    {
        // A match, and every folder above it, so a hit still says where it lives. The
        // entries are in reading order, so the folders standing open above a row are
        // exactly the ones on this stack.
        juce::Array<int> open;
        juce::Array<bool> keep;

        keep.insertMultiple (0, false, entries.size());

        for (int i = 0; i < entries.size(); ++i)
        {
            const auto& entry = entries[i];

            open.removeRange (entry.depth, open.size());

            if (entry.isFolder)
            {
                open.add (i);
                continue;
            }

            if (! entry.file.getFileNameWithoutExtension().containsIgnoreCase (wanted))
                continue;

            keep.set (i, true);

            for (const auto ancestor : open)
                keep.set (ancestor, true);
        }

        // Every folder that survived is standing open, because the only reason it is
        // here is the matches listed under it.
        for (int i = 0; i < entries.size(); ++i)
        {
            if (! keep[i])
                continue;

            auto row = entries[i];
            row.open = row.isFolder;
            shown.add (row);
        }
    }

    // Held where it was. Rows are only ever added or taken away under the folder that
    // changed, so the rows above it -- the one somebody clicked among them -- stay put,
    // unless the list has become too short to be scrolled that far. Rebuilt without
    // this, the list could jump away from the folder somebody had just opened.
    const auto position = list.getViewport()->getViewPosition();
    const auto keep = selectedFile; // the list's own moves below report back into it

    list.updateContent();
    list.getViewport()->setViewPosition (position);

    // The selection is a row number, so it is put back on the file it was on -- without
    // scrolling to it -- or taken off.
    list.deselectAllRows();

    for (int row = 0; row < shown.size(); ++row)
    {
        if (! shown.getReference (row).isFolder && shown.getReference (row).file == keep)
        {
            list.selectRow (row, true);
            break;
        }
    }

    selectedFile = keep;
    repaint();
}

void LibraryPanel::toggleFolder (const juce::File& directory)
{
    // While a search is running it decides what is open, so a click would move a set
    // nothing on screen is drawn from: the arrow would do nothing now and something
    // unasked-for once the search was cleared.
    if (search.getText().isNotEmpty())
        return;

    const auto path = directory.getFullPathName();

    if (! expanded.contains (path))
        expanded.add (path);
    else
        expanded.removeString (path);

    applyFilter();
}

int LibraryPanel::getScrollPosition() const
{
    return list.getViewport()->getViewPositionY();
}

void LibraryPanel::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a folder of cabinet responses",
                                                   folder.isDirectory() ? folder : juce::File());

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& browser)
                          {
                              const auto chosen = browser.getResult();

                              if (! chosen.isDirectory())
                                  return;

                              setFolder (chosen);

                              if (onFolderChosen != nullptr)
                                  onFolderChosen (chosen);
                          });
}

//==============================================================================
int LibraryPanel::getNumRows()
{
    return shown.size();
}

void LibraryPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                                     bool selected)
{
    if (! juce::isPositiveAndBelow (row, shown.size()))
        return;

    const auto& entry = shown.getReference (row);

    auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.0f, 1.0f);

    if (selected && ! entry.isFolder)
    {
        g.setColour (Theme::accent());
        g.fillRect (bounds);
    }

    bounds.removeFromLeft ((float) (entry.depth * indentWidth));

    const auto chevron = bounds.removeFromLeft ((float) chevronWidth);

    if (entry.isFolder)
        drawChevron (g, chevron, entry.open, Theme::phLabel());

    // A folder is somewhere to go rather than something to load, so it is drawn as the
    // brighter of the two: the names under it are what the eye should be running down.
    g.setColour (entry.isFolder || selected ? Theme::phInk() : Theme::phDim());

    g.setFont (Ui::medium (8.5f));

    // Without the extension. Every one of them is an audio file -- that is what the
    // list is -- so four characters of ".wav" on every row is four characters of the
    // name gone at the width this panel actually has.
    g.drawText (entry.isFolder ? entry.file.getFileName()
                               : entry.file.getFileNameWithoutExtension(),
                bounds.reduced (4.0f, 0.0f), juce::Justification::centredLeft, true);
}

juce::var LibraryPanel::getDragSourceDescription (const juce::SparseSet<int>& rows)
{
    if (rows.isEmpty())
        return {};

    const auto row = rows[0];

    if (! juce::isPositiveAndBelow (row, shown.size()))
        return {};

    const auto& entry = shown.getReference (row);

    // A folder is not a cabinet, and a strip that accepted one would have to guess which
    // of the things inside it was meant.
    if (entry.isFolder)
        return {};

    // The path, which is all a strip needs to load it. Carried as the drag's
    // description rather than as an external file drag so that a drag inside the window
    // stays inside it -- an OS file drag would hand the file to whatever is behind the
    // plugin as readily as to a strip.
    return entry.file.getFullPathName();
}

void LibraryPanel::listBoxItemClicked (int row, const juce::MouseEvent& event)
{
    if (! juce::isPositiveAndBelow (row, shown.size()))
        return;

    const auto& entry = shown.getReference (row);

    if (! entry.isFolder)
        return;

    // The second press of a double-click arrives here as well, and toggling on both
    // would open the folder and shut it again -- which reads as the arrow not working.
    if (event.getNumberOfClicks() > 1)
        return;

    toggleFolder (entry.file);
}

void LibraryPanel::selectedRowsChanged (int lastRowSelected)
{
    selectedFile = juce::isPositiveAndBelow (lastRowSelected, shown.size()) && ! shown.getReference (lastRowSelected).isFolder
                       ? shown.getReference (lastRowSelected).file
                       : juce::File();
}

void LibraryPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    juce::ignoreUnused (row);
}

//==============================================================================
void LibraryPanel::paint (juce::Graphics& g)
{
    // The section's title, in the face every section title on the page is set in.
    Ui::textOnCaps (g, "LIBRARY", getLocalBounds().removeFromTop (titleHeight).toFloat(),
                    Ui::spaced (Ui::heavy (11.0f), 2.0f), Theme::phInk());

    // The list sits in a well, as the graph does.
    const auto area = list.getBounds().toFloat();

    g.setColour (Theme::phWell());
    g.fillRect (area);

    if (! shown.isEmpty())
        return;

    // Something to read in the space the list would fill, which is different from an
    // empty box: one says there is nothing here, the other says nothing at all.
    const auto empty = area.reduced (16.0f, 24.0f);

    g.setColour (Theme::phLabel());
    g.setFont (Ui::medium (8.0f));
    g.drawFittedText (! folder.isDirectory() ? "Choose a folder to list cabinets,\n"
                                               "then drag one onto the table"
                      : entries.isEmpty()     ? "No responses in this folder"
                                              : "Nothing matches that",
                      empty.toNearestInt(), juce::Justification::centredTop, 3);
}

void LibraryPanel::paintOverChildren (juce::Graphics& g)
{
    // A magnifying glass at the start of the field, which is what says it searches. Drawn
    // over it rather than in it: a TextEditor paints its whole ground.
    const auto field = search.getBounds().toFloat();
    const auto lens = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ field.getX() + 12.0f, field.getCentreY() - 1.0f });

    g.setColour (Theme::phLabel());
    g.drawEllipse (lens, 1.35f);
    g.drawLine (lens.getRight() - 1.5f, lens.getBottom() - 1.5f, lens.getRight() + 2.5f, lens.getBottom() + 2.5f, 1.35f);
}

void LibraryPanel::resized()
{
    auto area = getLocalBounds();

    // The title on the left of its row and the folder button on the right of it, standing
    // on the same line as the graph's views beside it.
    auto heading = area.removeFromTop (titleHeight);
    browse.setBounds (heading.removeFromRight (browseWidth).withSizeKeepingCentre (browseWidth, Ui::Space::row));
    area.removeFromTop (Ui::Space::gutter);

    search.setBounds (area.removeFromTop (Ui::Space::row));
    area.removeFromTop (gap);

    list.setBounds (area);
}
