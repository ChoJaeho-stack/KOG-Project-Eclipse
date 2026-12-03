#pragma once

#include "Campaign.h"
#include <filesystem>

enum class SaveResult { Ok, Missing, Corrupt, Error };

SaveResult ReadCampaignSave(const std::filesystem::path& path, CampaignState& state);
SaveResult WriteCampaignSave(const std::filesystem::path& path, const CampaignState& state);
