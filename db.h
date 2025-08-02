#ifndef DB_H
#define DB_H

#include <string>
#include <vector>

struct LeaderboardEntry {
    std::string name;
    int score;
};

void initialize_db();
std::vector<LeaderboardEntry> get_leaderboard_entries();

#endif
