#include "ModelBar.h"
#include "PluginProcessor.h"

namespace lyrebird {

// ---------------------------------------------------------------------------
// Anonymous helpers
// ---------------------------------------------------------------------------

namespace {

struct CaseInsensitiveFileComparator {
    static int compareElements(const juce::File& a, const juce::File& b) {
        return a.getFileName().compareIgnoreCase(b.getFileName());
    }
};

juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName     = "Lyrebird";
    opts.filenameSuffix      = "settings";
    opts.folderName          = "Lyrebird";
    opts.osxLibrarySubFolder = "Application Support";
    return opts;
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// Construction / destruction
// ---------------------------------------------------------------------------

ModelBar::ModelBar(LyrebirdAudioProcessor& processor)
    : processor_(processor)
    , prevButton_("\xe2\x80\xb9")               // ‹
    , nextButton_("\xe2\x80\xba")               // ›
    , browseButton_("Browse")
    , dismissButton_("\xc3\x97")                // ×
    , locateButton_("Locate\xe2\x80\xa6")       // Locate…
{
    // ---- Bar row ----
    prevButton_.setTooltip("Load the previous model in this folder");
    addAndMakeVisible(prevButton_);
    prevButton_.onClick = [this] { navigatePrev(); };

    nameButton_.setButtonText("No model loaded");
    nameButton_.setTooltip("Click to choose from models in this folder");
    addAndMakeVisible(nameButton_);
    nameButton_.onClick = [this] { showNameMenu(); };

    nextButton_.setTooltip("Load the next model in this folder");
    addAndMakeVisible(nextButton_);
    nextButton_.onClick = [this] { navigateNext(); };

    browseButton_.setTooltip("Browse for a model file (.json)");
    addAndMakeVisible(browseButton_);
    browseButton_.onClick = [this] { openBrowse(); };

    // ---- Status row ----
    statusLabel_.setFont(Theme::statusFont());
    statusLabel_.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    statusLabel_.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(statusLabel_);

    dismissButton_.setTooltip("Dismiss this error");
    dismissButton_.setVisible(false);
    addChildComponent(dismissButton_);
    dismissButton_.onClick = [this] {
        showError_ = false;
        errorText_.clear();
        applyState();
        resized();
    };

    locateButton_.setTooltip("Browse to find the missing model file");
    locateButton_.setVisible(false);
    addChildComponent(locateButton_);
    locateButton_.onClick = [this] { openLocate(); };

    // ---- Listen for model status changes ----
    processor_.modelStatusBroadcaster.addChangeListener(this);

    // ---- Initial state ----
    refresh();
}

ModelBar::~ModelBar()
{
    processor_.modelStatusBroadcaster.removeChangeListener(this);
}

// ---------------------------------------------------------------------------
// ChangeListener
// ---------------------------------------------------------------------------

void ModelBar::changeListenerCallback(juce::ChangeBroadcaster* /*source*/)
{
    refresh();
}

// ---------------------------------------------------------------------------
// Component overrides
// ---------------------------------------------------------------------------

void ModelBar::paint(juce::Graphics& /*g*/) {}

void ModelBar::resized()
{
    const int w = getWidth();
    if (w <= 0) return;

    constexpr int kPad   = 8;
    constexpr int kBtnH  = 24;
    constexpr int kPrevW = 28;
    constexpr int kNextW = 28;
    constexpr int kBrwsW = 72;
    constexpr int kGap   = 4;
    constexpr int kDismW = 24;
    constexpr int kLocW  = 60;

    // ---- Bar row (y = 0, height = kBarH) ----
    const int barMidY = (kBarH - kBtnH) / 2;

    prevButton_.setBounds(kPad, barMidY, kPrevW, kBtnH);

    const int nameLeft  = kPad + kPrevW + kGap;
    const int nameRight = w - kPad - kBrwsW - kGap - kNextW - kGap;
    nameButton_.setBounds(nameLeft, barMidY, nameRight - nameLeft, kBtnH);

    nextButton_.setBounds(nameRight + kGap, barMidY, kNextW, kBtnH);
    browseButton_.setBounds(w - kPad - kBrwsW, barMidY, kBrwsW, kBtnH);

    // ---- Status row (y = kBarH, height = kStatusH) ----
    const bool hasDismiss = dismissButton_.isVisible();
    const bool hasLocate  = locateButton_.isVisible();

    int rightReserved = 0;
    if (hasDismiss) rightReserved = kDismW + kGap;
    if (hasLocate)  rightReserved = kLocW  + kGap;

    statusLabel_.setBounds(kPad, kBarH, w - kPad * 2 - rightReserved, kStatusH);

    const int statusBtnY = kBarH + (kStatusH - kBtnH) / 2;
    if (hasDismiss)
        dismissButton_.setBounds(w - kPad - kDismW, statusBtnY, kDismW, kBtnH);
    if (hasLocate)
        locateButton_.setBounds(w - kPad - kLocW, statusBtnY, kLocW, kBtnH);
}

// ---------------------------------------------------------------------------
// refresh()
// ---------------------------------------------------------------------------

void ModelBar::refresh()
{
    const auto status = processor_.getModelStatus();

    // Detect a new error (non-empty lastError that we have not seen before).
    if (status.lastError.isNotEmpty() && status.lastError != lastSeenError_) {
        showError_ = true;
        errorText_ = status.lastError;
    }
    lastSeenError_ = status.lastError;

    // A successful load clears any stale error display.
    if (status.state == ModelStatus::State::Loaded && status.lastError.isEmpty()) {
        showError_ = false;
        errorText_.clear();
    }

    applyState();
    resized();
    repaint();
}

// ---------------------------------------------------------------------------
// applyState() — update all child components from processor status + showError_
// ---------------------------------------------------------------------------

void ModelBar::applyState()
{
    const auto status = processor_.getModelStatus();

    // Hoist the directory listing so it is issued at most once per applyState()
    // call rather than up to twice when the state is Loaded.
    const auto models = (status.state == ModelStatus::State::Loaded)
                            ? listModelsInCurrentFolder()
                            : juce::Array<juce::File>{};

    // ---- Name button ----
    if (status.state == ModelStatus::State::Loaded) {
        nameButton_.setButtonText(
            juce::File(status.file).getFileNameWithoutExtension());
        nameButton_.setColour(juce::TextButton::textColourOffId, Theme::text());
        nameButton_.setEnabled(true);
    } else if (status.state == ModelStatus::State::Missing) {
        nameButton_.setButtonText(
            juce::File(status.file).getFileNameWithoutExtension());
        nameButton_.setColour(juce::TextButton::textColourOffId, Theme::warning());
        nameButton_.setEnabled(false);
    } else {
        nameButton_.setButtonText("No model loaded");
        nameButton_.setColour(juce::TextButton::textColourOffId, Theme::textSecondary());
        nameButton_.setEnabled(false);
    }

    // ---- Prev / Next — enabled only when Loaded and multiple files in folder ----
    const bool canNavigate = (status.state == ModelStatus::State::Loaded)
                                 && models.size() > 1;
    prevButton_.setEnabled(canNavigate);
    nextButton_.setEnabled(canNavigate);

    // ---- Status line ----
    if (showError_) {
        statusLabel_.setText(errorText_, juce::dontSendNotification);
        statusLabel_.setColour(juce::Label::textColourId, Theme::error());
        dismissButton_.setVisible(true);
        locateButton_.setVisible(false);
        return;
    }

    dismissButton_.setVisible(false);

    switch (status.state) {
        case ModelStatus::State::Loaded: {
            // "Buffer: 512  •  Hidden: 128  •  Layers: 3  •  2 of 5"
            const int idx = indexOfCurrentModel(models);
            juce::String posInfo;
            if (idx >= 0 && models.size() > 1)
                posInfo = "  \xe2\x80\xa2  "
                          + juce::String(idx + 1)
                          + " of "
                          + juce::String(models.size());

            const juce::String info =
                juce::String::formatted(
                    "Buffer: %d  \xe2\x80\xa2  Hidden: %d  \xe2\x80\xa2  Layers: %d",
                    processor_.getModelBufferLength(),
                    processor_.getModelHiddenSize(),
                    processor_.getModelNumLayers())
                + posInfo;

            statusLabel_.setText(info, juce::dontSendNotification);
            statusLabel_.setColour(juce::Label::textColourId, Theme::textSecondary());
            locateButton_.setVisible(false);
            break;
        }

        case ModelStatus::State::Empty:
            statusLabel_.setText(
                "No model loaded \xe2\x80\x94 drop a .json file here, or click Browse.",
                juce::dontSendNotification);
            statusLabel_.setColour(juce::Label::textColourId, Theme::textSecondary());
            locateButton_.setVisible(false);
            break;

        case ModelStatus::State::Missing: {
            const auto folder = juce::File(status.file).getParentDirectory();
            statusLabel_.setText(
                "Model not found in " + folder.getFullPathName(),
                juce::dontSendNotification);
            statusLabel_.setColour(juce::Label::textColourId, Theme::warning());
            locateButton_.setVisible(true);
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// File loading
// ---------------------------------------------------------------------------

void ModelBar::loadFile(const juce::File& file)
{
    // Remember the folder before the load attempt (useful even on failure).
    saveLastFolder(file.getParentDirectory());

    // loadModel() broadcasts a status change via modelStatusBroadcaster;
    // our ChangeListener will call refresh() automatically.  Call refresh()
    // now too so the UI updates immediately without waiting for the next
    // message-loop iteration; the ChangeListener will fire again
    // asynchronously, causing a harmless second refresh on success.
    processor_.loadModel(file);
    refresh();
}

// ---------------------------------------------------------------------------
// Navigation
// ---------------------------------------------------------------------------

void ModelBar::navigatePrev()
{
    const auto models = listModelsInCurrentFolder();
    if (models.isEmpty()) return;

    const int idx    = indexOfCurrentModel(models);
    const int newIdx = (idx <= 0) ? models.size() - 1 : idx - 1;
    loadFile(models[newIdx]);
}

void ModelBar::navigateNext()
{
    const auto models = listModelsInCurrentFolder();
    if (models.isEmpty()) return;

    const int idx    = indexOfCurrentModel(models);
    const int newIdx = (idx < 0 || idx >= models.size() - 1) ? 0 : idx + 1;
    loadFile(models[newIdx]);
}

// ---------------------------------------------------------------------------
// Browse / Locate
// ---------------------------------------------------------------------------

void ModelBar::openBrowse()
{
    fileChooser_ = std::make_unique<juce::FileChooser>(
        "Select Lyrebird Model",
        getBrowseStartFolder(),
        "*.json");

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles;

    fileChooser_->launchAsync(
        flags,
        [this, safeThis = juce::Component::SafePointer<ModelBar>(this)]
        (const juce::FileChooser& fc)
        {
            if (safeThis == nullptr) return;
            const auto file = fc.getResult();
            if (file.existsAsFile())
                loadFile(file);
        });
}

void ModelBar::openLocate()
{
    openBrowse();  // same behaviour; button label differs by state only
}

// ---------------------------------------------------------------------------
// Name menu
// ---------------------------------------------------------------------------

void ModelBar::showNameMenu()
{
    auto models = listModelsInCurrentFolder();
    if (models.isEmpty()) return;

    const int currentIdx = indexOfCurrentModel(models);

    juce::PopupMenu menu;
    for (int i = 0; i < models.size(); ++i)
        menu.addItem(i + 1, models[i].getFileNameWithoutExtension(),
                     /*isActive=*/true, /*isTicked=*/i == currentIdx);

    menu.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(&nameButton_),
        [this,
         safeThis = juce::Component::SafePointer<ModelBar>(this),
         models = std::move(models)](int result)
        {
            if (safeThis == nullptr) return;
            if (result > 0 && result <= models.size())
                loadFile(models[result - 1]);
        });
}

// ---------------------------------------------------------------------------
// Folder helpers
// ---------------------------------------------------------------------------

juce::Array<juce::File> ModelBar::listModelsInCurrentFolder() const
{
    const auto status = processor_.getModelStatus();
    if (status.file.isEmpty()) return {};

    const juce::File folder = juce::File(status.file).getParentDirectory();
    if (!folder.isDirectory()) return {};

    juce::Array<juce::File> models;
    folder.findChildFiles(models, juce::File::findFiles,
                          /*searchRecursively=*/false, "*.json");

    CaseInsensitiveFileComparator comp;
    models.sort(comp);

    return models;
}

int ModelBar::indexOfCurrentModel(const juce::Array<juce::File>& models) const
{
    const auto status = processor_.getModelStatus();
    if (status.file.isEmpty()) return -1;

    const juce::File current(status.file);
    for (int i = 0; i < models.size(); ++i) {
        if (models[i] == current)
            return i;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Browse folder preference
// ---------------------------------------------------------------------------

juce::File ModelBar::getBrowseStartFolder() const
{
    // 1. Current (or missing) model's folder.
    const auto status = processor_.getModelStatus();
    if (status.file.isNotEmpty()) {
        const juce::File folder = juce::File(status.file).getParentDirectory();
        if (folder.isDirectory()) return folder;
    }

    // 2. Last folder remembered in a per-user settings file.
    juce::PropertiesFile prefs(settingsOptions());
    const auto lastFolder = prefs.getValue("lastModelFolder");
    if (lastFolder.isNotEmpty()) {
        const juce::File f(lastFolder);
        if (f.isDirectory()) return f;
    }

    // 3. Documents folder.
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
}

void ModelBar::saveLastFolder(const juce::File& folder)
{
    if (!folder.isDirectory()) return;

    juce::PropertiesFile prefs(settingsOptions());
    prefs.setValue("lastModelFolder", folder.getFullPathName());
    prefs.saveIfNeeded();
}

} // namespace lyrebird
