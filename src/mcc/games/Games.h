#pragma once

#include <memory>
#include <string>
#include <vector>

// Community custom games: a map and a mode that belong together, each described by a small file, started with one
// button instead of through a lobby (docs/CUSTOM_GAMES.md). The Games blade (mcc/guide/GamesPage) is their menu.
namespace MCC::Games {
    // ---- the list (Catalog.cpp): <MCC>/alpha_ring/games, looked at every second, so files put there show up by
    // themselves. What was found, and what's wrong with a file, is written to _status.json there.
    struct Game {
        std::string file;            // its .json, from the folder on
        std::string name, by, how;   // how: a line or two on how it's played
        std::string map, mode;       // as the file has them
        int title = -1;              // which Halo: an index for Title()
        int least = 0, most = 0;     // players it's good for, 0: not said
        std::wstring map_file, mode_file;
        int map_number = -1;         // instead of a file: Halo: CE and Halo 2
        std::string problem;         // why it can't be started, empty: it can

        bool Fits(int players) const { return (!least || players >= least) && (!most || players <= most); }
    };
    using List = std::shared_ptr<const std::vector<Game>>;
    List Games(); // by name; never null
    void Refused(const Game& game, const std::string& why); // the Halo it's for can't read its files: until any file changes

    struct TitleInfo {
        const char* name;       // "Halo 3"
        const char* folder;     // its folder in MCC's, and its DLL's name
        int number;             // what MCC's launch calls it
        bool map_files;         // has Forge maps; else maps go by name
        std::vector<const char*> aliases; // in a .json
    };
    const TitleInfo& Title(int title);

    // ---- starting one (Launch.cpp)
    enum class Stage {
        Idle,
        Leaving,  // the game that was running
        Waiting,  // for MCC to have its games loaded again
        Loading,  // started; not running yet
        Playing,
        Failed,   // Problem() says why
    };
    bool Available();         // this MCC build has what it takes
    void Start(const Game& game); // ends the running game, if any
    void Cancel();            // while Leaving or Waiting; clears Failed
    Stage Now();
    std::string Problem();
    Game Current();           // the last one started

    // ---- how it went (Results.cpp)
    struct Score {
        int seat = -1;        // -1: nobody of ours
        int team = -1;
        int place = 0;        // 0: first; the same for a tie
        int score = 0, kills = 0, assists = 0, deaths = 0;
    };
    struct Results {
        bool teams = false;
        std::vector<Score> scores; // best first
    };
    Results LastResults();
    void ForgetResults();
    void OnResults(const void* results); // from the game, as its match ends (CGameManager)

    // Everyone picks the next game after each: the saved choice.
    bool VoteAfter();
    void SetVoteAfter(bool on);

    void Initialize();
}
