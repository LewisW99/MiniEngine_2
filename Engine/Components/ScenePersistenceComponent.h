#pragma once

#include <string>

struct ScenePersistenceComponent
{
    bool persistentAcrossScenes = false;
    bool saveEntityState = true;
    bool restoreOnLoad = true;
    std::string persistenceKey;
    std::string onBeforeSceneUnload;
    std::string onAfterSceneLoaded;
};
