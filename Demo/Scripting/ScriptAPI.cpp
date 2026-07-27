#include "ScriptAPI.h"
#include "../../Engine/Scripting/ScriptApiRegistry.h"

#include <algorithm>

const std::vector<ScriptApiCategory>& GetScriptAPI()
{
    static const std::vector<ScriptApiCategory> api = []
        {
            std::vector<ScriptApiCategory> categories;
            for (const auto& reflected : ScriptApiRegistry::Functions())
            {
                auto category = std::find_if(categories.begin(), categories.end(),
                    [&reflected](const ScriptApiCategory& value) { return value.name == reflected.module; });
                if (category == categories.end())
                {
                    categories.push_back({ reflected.module, "Generated from MiniEngine scripting API v" +
                        std::to_string(ScriptApiRegistry::CurrentVersion), {} });
                    category = std::prev(categories.end());
                }
                category->functions.push_back({ reflected.name, reflected.signature, reflected.description, {} });
            }
            return categories;
        }();
    return api;
}
