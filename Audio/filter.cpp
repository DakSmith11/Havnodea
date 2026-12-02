
#include "filter.h"

#include <algorithm>
#include <utility>

using namespace std;

namespace
{
    bool Same_Channel(const Channel_Key& a, const Channel_Key& b)
    { return a.partID == b.partID && a.staff == b.staff && a.voice == b.voice; }
}

size_t Filter_Manager::Group_Index(Choir_Group group)
{
    switch (group)
    {
        case Choir_Group::Soprano: return 0;
        case Choir_Group::Alto:    return 1;
        case Choir_Group::Tenor:   return 2;
        case Choir_Group::Bass:    return 3;
        case Choir_Group::Piano:   return 4;
    }

    return 5;
}

bool Filter_Manager::Configure(const Rendered_Song& song, const vector<Channel_Assignment>& assignments)
{
    if (song.channels.empty() || assignments.size() != song.channels.size())
    { return false; }

    // Require exactly one assignment record for
    // every rendered source channel.
    for (const auto& channel : song.channels)
    {
        size_t matches = 0;

        for (const auto& assignment : assignments)
        {
            if (!Same_Channel(channel.key, assignment.key))
            { continue; }

            if (assignment.groups.empty())
            { return false; }

            for (Choir_Group group : assignment.groups)
            {
                if (Group_Index(group) >= enabled_.size())
                { return false; }
            }

            ++matches;
        }

        if (matches != 1)
        { return false; }
    }

    assignments_ = assignments;
    enabled_.fill(true);

    return true;
}
bool Filter_Manager::Set_Group_Enabled(Choir_Group group, bool enabled)
{
    const size_t index = Group_Index(group);

    if (index >= enabled_.size())
    { return false; }

    enabled_[index] = enabled;
    return true;
}
bool Filter_Manager::Is_Group_Enabled(Choir_Group group) const
{
    const size_t index = Group_Index(group);
    return index < enabled_.size() && enabled_[index];
}
bool Filter_Manager::Apply(Playback_Engine& playback) const
{
    const auto& channels = playback.Get_Channels();

    if (assignments_.empty() || assignments_.size() != channels.size())
    { return false; }

    // First verify that Playback contains the expected
    // channels. Do not partially apply an invalid map.
    for (const auto& assignment : assignments_)
    {
        bool found = false;

        for (const auto& channel : channels)
        {
            if (Same_Channel(assignment.key, channel.key))
            {
                found = true;
                break;
            }
        }

        if (!found)
        { return false; }
    }

    // Resolve each channel from its group membership.
    // A channel is enabled if ANY of its groups is enabled.
    for (const auto& assignment : assignments_)
    {
        bool active = false;

        for (Choir_Group group : assignment.groups)
        {
            if (Is_Group_Enabled(group))
            {
                active = true;
                break;
            }
        }

        if (!playback.Set_Channel_Enabled(assignment.key, active))
        { return false; }
    }

    return true;
}
