#include "manager.hpp"

#include "GlobalNamespace/LevelCollectionNavigationController.hpp"
#include "GlobalNamespace/LevelCollectionViewController.hpp"
#include "GlobalNamespace/LevelFilteringNavigationController.hpp"
#include "GlobalNamespace/LevelSelectionNavigationController.hpp"
#include "bsml/shared/BSML/MainThreadScheduler.hpp"
#include "bsml/shared/Helpers/getters.hpp"
#include "customtypes/allsongs.hpp"
#include "customtypes/mainmenu.hpp"
#include "customtypes/playlistgrid.hpp"
#include "customtypes/playlistinfo.hpp"
#include "customtypes/playlistsongs.hpp"
#include "main.hpp"
#include "metacore-bs/shared/songs.hpp"
#include "playlistcore/shared/PlaylistCore.hpp"
#include "shortcuts.hpp"
#include "songcore/shared/SongCore.hpp"
#include "utils.hpp"
#include "web-utils/shared/WebUtils.hpp"

using namespace PlaylistManager;

namespace Manager {
    std::optional<PlaylistCore::Playlist> addingPlaylist = std::nullopt;
    PlaylistCore::Playlist* selectedPlaylist = nullptr;
    GlobalNamespace::BeatmapLevel* selectedLevel = nullptr;
    bool shouldReload = false;
    std::string packIdFromShortcut = "";

    PlaylistCore::Playlist* processingPlaylist = nullptr;
    bool syncing = false;
    bool downloading = false;

    GlobalNamespace::BeatmapLevel* addingLevel = nullptr;

    GlobalNamespace::LevelSelectionNavigationController* selectionController;

    GlobalNamespace::LevelSelectionNavigationController* GetSelectionNavigationController() {
        if (!selectionController)
            selectionController = UnityEngine::Object::FindObjectOfType<GlobalNamespace::LevelSelectionNavigationController*>(true);
        return selectionController;
    }

    void PresentMenu() {
        selectedLevel = MetaCore::Songs::GetSelectedLevel(false);
        BSML::Helpers::GetMainFlowCoordinator()->YoungestChildFlowCoordinatorOrSelf()->PresentFlowCoordinator(
            MainMenu::GetInstance(), nullptr, HMUI::ViewController::AnimationDirection::Horizontal, false, false
        );
    }

    void Invalidate() {
        addingPlaylist = std::nullopt;
        selectedPlaylist = nullptr;
        selectedLevel = nullptr;
        shouldReload = false;
        packIdFromShortcut = "";
        processingPlaylist = nullptr;
        syncing = false;
        downloading = false;
        selectionController = nullptr;
        Shortcuts::Invalidate();
    }

    void PresentAddShortcut(GlobalNamespace::BeatmapLevel* level) {
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        MainMenu::GetInstance()->presentDestination = 0;
        addingLevel = level;
        PresentMenu();
    }

    void PresentCreateShortcut() {
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        ResetAddition();
        MainMenu::GetInstance()->presentDestination = 1;
        PresentMenu();
    }

    void PresentEditShortcut(PlaylistCore::Playlist* playlist) {
        if (!playlist)
            return;
        if (auto nav = GetSelectionNavigationController())
            packIdFromShortcut = (std::string) nav->selectedBeatmapLevelPack->packID;
        selectedPlaylist = playlist;
        MainMenu::GetInstance()->presentDestination = 2;
        PresentMenu();
    }

    void PresentEditShortcut(GlobalNamespace::BeatmapLevelPack* pack) {
        PresentEditShortcut(PlaylistCore::GetPlaylistWithPrefix(pack->packID));
    }

    bool InAddShortcut() {
        return addingLevel != nullptr;
    }

    void OnDetailExit() {
        selectedPlaylist = nullptr;
    }

    void OnMenuExit() {
        if (shouldReload)
            Reload();
        // fix weird view controller layout issue and update playlists if necessary
        auto nav = GetSelectionNavigationController();
        if (nav && nav->_levelFilteringNavigationController->isInViewControllerHierarchy) {
            auto filter = nav->_levelFilteringNavigationController;
            filter->LayoutViewControllers(filter->viewControllers);
            if (!packIdFromShortcut.empty())
                filter->_levelPackIdToBeSelectedAfterPresent = packIdFromShortcut;
            filter->UpdateCustomSongs();
            // check that the task is completed instantly (it should be)
            if (!filter->_cancellationTokenSource && selectedLevel)
                nav->_levelCollectionNavigationController->SelectLevel(selectedLevel);
        }
        selectedPlaylist = nullptr;
        selectedLevel = nullptr;
        addingPlaylist = std::nullopt;
        addingLevel = nullptr;
        packIdFromShortcut = "";
    }

    bool IsCreatingPlaylist() {
        return addingPlaylist.has_value();
    }

    PlaylistCore::Playlist* GetSyncing() {
        if (syncing)
            return processingPlaylist;
        return nullptr;
    }

    PlaylistCore::Playlist* GetDownloading() {
        if (downloading)
            return processingPlaylist;
        return nullptr;
    }

    PlaylistCore::Playlist* GetSelectedPlaylist() {
        return selectedPlaylist;
    }

    void SelectPlaylist(PlaylistCore::Playlist* playlist) {
        logger.info("playlist {} ({}) selected", playlist->name, fmt::ptr(playlist));
        if (addingLevel) {
            PlaylistCore::AddSongToPlaylist(playlist, addingLevel);
            Shortcuts::RefreshPlaylistList();
            addingLevel = nullptr;
            MainMenu::GetInstance()->HandleScreenSystemBackButtonWasPressed();
            return;
        }
        // todo: confirm cancel (or do something else idk)
        addingPlaylist.reset();
        selectedPlaylist = playlist;
        MainMenu::GetInstance()->ShowDetail();
    }

    void BeginAddition() {
        if (IsCreatingPlaylist())
            return;
        ResetAddition();
    }

    void ResetAddition() {
        addingPlaylist.emplace();
        auto& json = addingPlaylist->playlistJSON;
        json.playlistTitle = "New Playlist";
        json.playlistAuthor = "Playlist Manager";
        selectedPlaylist = &addingPlaylist.value();
        PlaylistInfo::GetInstance()->Refresh();
        MainMenu::GetInstance()->ShowCreation();
    }

    void ConfirmAddition(bool select) {
        logger.info("adding new playlist {}", addingPlaylist->playlistJSON.playlistTitle);
        shouldReload = false;
        auto [_, added] = PlaylistCore::AddPlaylist(addingPlaylist->playlistJSON, true);
        if (addingPlaylist->imageIndex != -1)
            PlaylistCore::ChangePlaylistCover(added, addingPlaylist->imageIndex);
        addingPlaylist.reset();
        selectedPlaylist = nullptr;
        PlaylistGrid::GetInstance()->Refresh();
        MainMenu::GetInstance()->ShowGrid();
        if (select)
            SelectPlaylist(added);
    }

    void CancelAddition() {
        addingPlaylist.reset();
        selectedPlaylist = nullptr;
        MainMenu::GetInstance()->ShowGrid();
    }

    void SetShouldReload(PlaylistCore::Playlist* fullReloadPlaylist) {
        shouldReload = true;
        if (fullReloadPlaylist)
            PlaylistCore::MarkPlaylistForReload(fullReloadPlaylist);
    }

    void Reload() {
        shouldReload = false;
        PlaylistCore::ReloadPlaylists();
    }

    void SetPlaylistName(std::string value) {
        if (!selectedPlaylist)
            return;
        selectedPlaylist->playlistJSON.playlistTitle = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistAuthor(std::string value) {
        if (!selectedPlaylist)
            return;
        if (value.empty())
            selectedPlaylist->playlistJSON.playlistAuthor = std::nullopt;
        else
            selectedPlaylist->playlistJSON.playlistAuthor = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistDescription(std::string value) {
        if (!selectedPlaylist)
            return;
        selectedPlaylist->playlistJSON.playlistDescription = value;
        if (!addingPlaylist)
            selectedPlaylist->Save();
        // PlaylistInfo::GetInstance()->Refresh();
    }

    void SetPlaylistCover(int imageIndex) {
        if (!selectedPlaylist && !addingPlaylist)
            return;
        if (addingPlaylist)
            addingPlaylist->imageIndex = imageIndex;
        else
            PlaylistCore::ChangePlaylistCover(selectedPlaylist, imageIndex);
        PlaylistInfo::GetInstance()->Refresh();
    }

    void Delete() {
        if (!selectedPlaylist || addingPlaylist)
            return;
        logger.info("deleting playlist {}", selectedPlaylist->name);
        PlaylistCore::DeletePlaylist(selectedPlaylist);
        selectedPlaylist = nullptr;
        Reload();
        MainMenu::GetInstance()->ShowGrid();
    }

    void ClearHighlights() {
        if (!selectedPlaylist)
            return;
        for (auto& song : selectedPlaylist->playlistJSON.songs)
            song.difficulties.reset();
        if (!addingPlaylist)
            selectedPlaylist->Save();
    }

    void ClearUndownloaded() {
        if (!selectedPlaylist || addingPlaylist)
            return;
        PlaylistCore::RemoveMissingSongsFromPlaylist(selectedPlaylist);
        PlaylistInfo::GetInstance()->Refresh();
    }

    void ClearSync() {
        if (!selectedPlaylist)
            return;
        auto& json = selectedPlaylist->playlistJSON;
        if (json.customData)
            json.customData->syncURL.reset();
        if (!addingPlaylist)
            selectedPlaylist->Save();
        PlaylistInfo::GetInstance()->Refresh();
    }

    void DownloadProgress(int total, int done) {
        BSML::MainThreadScheduler::Schedule([total, done]() {
            logger.info("download progress {} {}/{}", processingPlaylist->name, done, total);

            auto progress = MainMenu::GetProgress();
            progress->gameObject->active = true;
            progress->subText1->text = fmt::format("{} / {}", done, total);
            progress->SetProgress(done / (float) total);
        });
    }

    void FinishDownload() {
        logger.info("finishing missing songs download {}", processingPlaylist->name);

        MainMenu::GetProgress()->gameObject->active = false;
        PlaylistCore::MarkPlaylistForReload(processingPlaylist);

        processingPlaylist = nullptr;
        downloading = false;
        SongCore::API::Loading::RefreshSongs();
        // songloader event will refresh
    }

    void FinishSync() {
        logger.info("finishing playlist sync {}", processingPlaylist->name);

        MainMenu::GetProgress()->gameObject->active = false;
        PlaylistCore::MarkPlaylistForReload(processingPlaylist);

        bool refreshSongs = downloading;
        processingPlaylist = nullptr;
        syncing = false;
        downloading = false;

        if (refreshSongs)
            SongCore::API::Loading::RefreshSongs();
        else
            PlaylistCore::ReloadPlaylists();
        shouldReload = false;
        // songloader events will refresh
    }

    void DownloadMissing() {
        if (!selectedPlaylist || processingPlaylist)
            return;
        logger.info("downloading missing songs for playlist {}", selectedPlaylist->name);

        processingPlaylist = selectedPlaylist;
        syncing = false;
        downloading = true;
        PlaylistInfo::GetInstance()->RefreshProcessing();

        PlaylistCore::DownloadMissingSongsFromPlaylist(processingPlaylist, FinishDownload, DownloadProgress);
    }

    void Sync() {
        if (!selectedPlaylist || processingPlaylist)
            return;
        logger.info("syncing playlist {}", selectedPlaylist->name);

        processingPlaylist = selectedPlaylist;
        downloading = false;
        syncing = true;
        PlaylistInfo::GetInstance()->RefreshProcessing();

        auto& json = processingPlaylist->playlistJSON;
        if (!json.customData.has_value() || !json.customData->syncURL.has_value())
            return;
        auto url = *json.customData->syncURL;

        WebUtils::GetAsync<WebUtils::StringResponse>({url}, [url](WebUtils::StringResponse response) {
            BSML::MainThreadScheduler::Schedule([url, response]() {
                if (!response.responseData || !response.IsSuccessful()) {
                    logger.error("{} request failed: {} {}", url, response.httpCode, response.curlStatus);
                    processingPlaylist = nullptr;
                    syncing = false;
                    PlaylistInfo::GetInstance()->RefreshProcessing();
                    return;
                }
                if (auto parsed = PlaylistCore::ReadPlaylistJSON(*response.responseData)) {
                    processingPlaylist->playlistJSON = std::move(*parsed);
                } else {
                    logger.error("reading playlist sync response failed ({})", url);
                }
                // keep sync url if none is downloaded
                if (!processingPlaylist->playlistJSON.customData)
                    processingPlaylist->playlistJSON.customData.emplace();
                if (!processingPlaylist->playlistJSON.customData->syncURL)
                    processingPlaylist->playlistJSON.customData->syncURL = url;
                processingPlaylist->Save();
                SetShouldReload(processingPlaylist);
                Reload();

                if (PlaylistCore::PlaylistHasMissingSongs(processingPlaylist)) {
                    downloading = true;
                    PlaylistInfo::GetInstance()->RefreshProcessing();
                    PlaylistCore::DownloadMissingSongsFromPlaylist(processingPlaylist, FinishSync, DownloadProgress);
                } else
                    FinishSync();
            });
        });
    }
}
