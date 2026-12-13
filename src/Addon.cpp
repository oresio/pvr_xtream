#include "XtreamClient.h"

#include <kodi/General.h>
#include <kodi/addon-instance/PVR.h>

#include <algorithm>
#include <map>
#include <memory>
#include <mutex>
#include <utility>
#include <string>
#include <vector>

namespace
{
struct KodiGroup
{
  int id{-1};
  unsigned int position{0};
  std::string name;
  std::vector<int> channelIds;
};
}

class XtreamPVRClient : public kodi::addon::CAddonBase,
                        public kodi::addon::CInstancePVRClient
{
public:
  XtreamPVRClient()
  {
    xtream::Credentials credentials;
    credentials.serverUrl = GetInstanceSettingString("server_url");
    credentials.username = GetInstanceSettingString("username");
    credentials.password = GetInstanceSettingString("password");
    credentials.streamFormat = GetInstanceSettingString("stream_format", "ts");
    credentials.backupServers = GetInstanceSettingString("backup_servers", "");

    if (credentials.serverUrl.empty() || credentials.username.empty() || credentials.password.empty())
    {
      kodi::Log(ADDON_LOG_ERROR, "Xtream PVR: server URL or credentials are missing");
      m_connectionError = "Configure server URL, username and password in add-on settings";
      return;
    }

    m_client = std::make_unique<xtream::Client>(std::move(credentials));
    LoadLiveData();
  }

  PVR_ERROR GetCapabilities(kodi::addon::PVRCapabilities& caps) override
  {
    caps.SetSupportsTV(true);
    caps.SetSupportsRadio(false);
    caps.SetSupportsChannelGroups(true);
    caps.SetSupportsEPG(true);
    caps.SetSupportsRecordings(false);
    caps.SetSupportsTimers(false);
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetBackendName(std::string& name) override
  {
    name = "Xtream Codes PVR Client";
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetBackendVersion(std::string& version) override
  {
    version = "0.3.3";
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetConnectionString(std::string& connection) override
  {
    connection = m_connectionError.empty() ? "Xtream Codes" : m_connectionError;
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetEPGForChannel(int channelUid,
                             time_t start,
                             time_t end,
                             kodi::addon::PVREPGTagsResultSet& results) override
  {
    const auto channel = std::find_if(m_channels.begin(), m_channels.end(),
                                      [channelUid](const xtream::LiveChannel& item)
                                      { return item.id == channelUid; });
    if (channel == m_channels.end() || !m_client)
      return PVR_ERROR_NO_ERROR;

    std::vector<xtream::EpgProgram> programs;
    bool hasCachedEpg = false;
    {
      std::lock_guard<std::mutex> lock(m_epgMutex);
      const auto cached = m_epgCache.find(channelUid);
      if (cached != m_epgCache.end())
      {
        programs = cached->second;
        hasCachedEpg = true;
      }
    }
    if (!hasCachedEpg)
    {
      std::string error;
      if (!m_client->GetShortEpg(channelUid, programs, error))
      {
        kodi::Log(ADDON_LOG_WARNING, "Xtream PVR: EPG unavailable for channel %d: %s",
                  channelUid, error.c_str());
        return PVR_ERROR_NO_ERROR;
      }
      std::lock_guard<std::mutex> lock(m_epgMutex);
      m_epgCache.emplace(channelUid, programs);
    }

    for (const auto& program : programs)
    {
      if (program.end <= start || program.start >= end)
        continue;
      kodi::addon::PVREPGTag tag;
      tag.SetUniqueBroadcastId(program.id > 0 ? static_cast<unsigned int>(program.id)
                                               : static_cast<unsigned int>(program.start));
      tag.SetUniqueChannelId(static_cast<unsigned int>(channelUid));
      tag.SetTitle(program.title);
      tag.SetPlot(program.description);
      tag.SetPlotOutline(program.description);
      tag.SetStartTime(program.start);
      tag.SetEndTime(program.end);
      results.Add(tag);
    }
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannelsAmount(int& amount) override
  {
    amount = static_cast<int>(m_channels.size());
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannels(bool radio, kodi::addon::PVRChannelsResultSet& results) override
  {
    if (radio)
      return PVR_ERROR_NO_ERROR;

    for (const auto& channel : m_channels)
    {
      kodi::addon::PVRChannel kodiChannel;
      kodiChannel.SetUniqueId(static_cast<unsigned int>(channel.id));
      kodiChannel.SetIsRadio(false);
      kodiChannel.SetChannelNumber(static_cast<unsigned int>(channel.channelNumber > 0
                                                                  ? channel.channelNumber
                                                                  : channel.id));
      kodiChannel.SetChannelName(channel.name);
      kodiChannel.SetIconPath(channel.logo);
      kodiChannel.SetIsHidden(false);
      kodiChannel.SetHasArchive(false);
      results.Add(kodiChannel);
    }
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannelGroupsAmount(int& amount) override
  {
    amount = static_cast<int>(m_groups.size());
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannelGroups(bool radio,
                             kodi::addon::PVRChannelGroupsResultSet& results) override
  {
    if (radio)
      return PVR_ERROR_NO_ERROR;

    for (const auto& group : m_groups)
    {
      kodi::addon::PVRChannelGroup kodiGroup;
      kodiGroup.SetIsRadio(false);
      kodiGroup.SetPosition(group.position);
      kodiGroup.SetGroupName(group.name);
      results.Add(kodiGroup);
    }
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannelGroupMembers(const kodi::addon::PVRChannelGroup& group,
                                   kodi::addon::PVRChannelGroupMembersResultSet& results) override
  {
    const auto found = std::find_if(m_groups.begin(), m_groups.end(),
                                    [&group](const KodiGroup& item)
                                    { return item.name == group.GetGroupName(); });
    if (found == m_groups.end())
      return PVR_ERROR_NO_ERROR;

    for (const int channelId : found->channelIds)
    {
      const auto channel = std::find_if(m_channels.begin(), m_channels.end(),
                                        [channelId](const xtream::LiveChannel& item)
                                        { return item.id == channelId; });
      if (channel == m_channels.end())
        continue;

      kodi::addon::PVRChannelGroupMember member;
      member.SetGroupName(group.GetGroupName());
      member.SetChannelUniqueId(static_cast<unsigned int>(channel->id));
      member.SetChannelNumber(static_cast<unsigned int>(channel->channelNumber > 0
                                                            ? channel->channelNumber
                                                            : channel->id));
      results.Add(member);
    }
    return PVR_ERROR_NO_ERROR;
  }

  PVR_ERROR GetChannelStreamProperties(const kodi::addon::PVRChannel& channel,
                                       PVR_SOURCE source,
                                       std::vector<kodi::addon::PVRStreamProperty>& properties) override
  {
    (void)source;
    const auto found = std::find_if(m_channels.begin(), m_channels.end(),
                                    [&channel](const xtream::LiveChannel& item)
                                    { return item.id == static_cast<int>(channel.GetUniqueId()); });
    if (found == m_channels.end() || found->streamUrl.empty())
      return PVR_ERROR_INVALID_PARAMETERS;

    properties.emplace_back(PVR_STREAM_PROPERTY_STREAMURL, found->streamUrl);
    properties.emplace_back(PVR_STREAM_PROPERTY_ISREALTIMESTREAM, "true");
    return PVR_ERROR_NO_ERROR;
  }

private:
  bool LoadLiveData()
  {
    if (!m_client)
      return false;

    std::string error;
    if (!m_client->TestConnection(error))
    {
      m_connectionError = error;
      kodi::Log(ADDON_LOG_ERROR, "Xtream PVR: authentication failed: %s", error.c_str());
      return false;
    }

    std::vector<xtream::LiveCategory> categories;
    std::vector<xtream::LiveChannel> channels;
    if (!m_client->GetLiveCategories(categories, error))
    {
      m_connectionError = error;
      kodi::Log(ADDON_LOG_ERROR, "Xtream PVR: unable to load categories: %s", error.c_str());
      return false;
    }
    if (!m_client->GetLiveChannels(channels, error))
    {
      m_connectionError = error;
      kodi::Log(ADDON_LOG_ERROR, "Xtream PVR: unable to load channels: %s", error.c_str());
      return false;
    }

    std::vector<KodiGroup> groups;
    std::map<int, std::size_t> groupIndex;
    for (const auto& category : categories)
    {
      KodiGroup group;
      group.id = category.id;
      group.position = static_cast<unsigned int>(groups.size() + 1);
      group.name = category.name;
      groupIndex[category.id] = groups.size();
      groups.emplace_back(std::move(group));
    }
    for (const auto& channel : channels)
    {
      const auto group = groupIndex.find(channel.categoryId);
      if (group != groupIndex.end())
        groups[group->second].channelIds.push_back(channel.id);
    }

    m_channels = std::move(channels);
    m_groups = std::move(groups);
    m_connectionError.clear();
    kodi::Log(ADDON_LOG_INFO, "Xtream PVR: loaded %d live channels in %d categories",
              static_cast<int>(m_channels.size()), static_cast<int>(m_groups.size()));
    return true;
  }

  std::unique_ptr<xtream::Client> m_client;
  std::vector<xtream::LiveChannel> m_channels;
  std::vector<KodiGroup> m_groups;
  std::string m_connectionError;
  std::mutex m_epgMutex;
  std::map<int, std::vector<xtream::EpgProgram>> m_epgCache;
};

ADDONCREATOR(XtreamPVRClient)
