
#ifndef FILTER_H
#define FILTER_H

#include <array>
#include <vector>

#include "playback.h"

using namespace std;

// User-facing musical groups.
enum class Choir_Group
{
    Soprano,
    Alto,
    Tenor,
    Bass,
    Piano
};

// A source channel may belong to more than one group.
struct Channel_Assignment
{
    Channel_Key key;
    vector<Choir_Group> groups;
};

class Filter_Manager
{
public:
    // Requires an explicit assignment for every
    // source channel in the rendered song.
    bool Configure(const Rendered_Song& song, const vector<Channel_Assignment>& assignments);
    bool Set_Group_Enabled(Choir_Group group, bool enabled);
    bool Is_Group_Enabled(Choir_Group group) const;

    // Send resolved channel states to Playback.
    bool Apply(Playback_Engine& playback) const;

private:
    static size_t Group_Index(Choir_Group group);

    vector<Channel_Assignment> assignments_;

    // All five groups initially enabled.
    array<bool, 5> enabled_ = {true, true, true, true, true};
};

#endif
