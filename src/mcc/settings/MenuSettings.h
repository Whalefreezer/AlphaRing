#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "input/MenuConfig.h"
#include "MenuState.h"

struct CGamepadMapping;
struct CUserProfile;

// Settings shared by the Xbox menu (F4) and the advanced menu (F1), kept in
// one binary file: the seats with their guests, the button layouts and the
// saved characters. The profiles have files of their own (Profiles.cpp). Either menu edits the same data, so a change made
// in one shows up in the other. Hold Mutex() around any access: the menus edit
// it on the render thread while game_setup/game_restart apply it on the game's.
namespace AlphaRing::MenuSettings {
    struct ButtonLayout {
        std::string name;
        ControllerProfileMapping buttons;
        int builtin = -1; // the MenuConfig profile it started as (0 = Default ... 5 = Recon), -1 for none
    };

    const char* ArmorGameName(int game);       // "Halo 2A", ...
    int ArmorItemGame(int game);               // its CUserProfile::eItemGame
    int CurrentArmorGame();                    // the running game's, or -1 (CE, Halo 2, ODST, none)

    // One game's armor: one value per armor field (ArmorValueIndex), then the
    // four ServiceTag characters. A field below 0 is unset and keeps the
    // game's own choice; a tag starting with 0 is unset.
    struct Character {
        std::string name;
        std::vector<int> values;
        std::string playerName; // UTF-8 username of the player it was saved from
        int game = ArmorReach;  // the ArmorGame it belongs to
    };

    std::recursive_mutex& Mutex();

    // Loads the menu file now and puts the saved player names, player count and
    // controls in place before the game asks for them. Needs g_menuConfig loaded
    // (Input::Init) first; doesn't need the game engine.
    void Initialize();

    MenuState& State();
    std::vector<ButtonLayout>& Layouts();
    std::vector<Character>& Characters();

    bool Save();

    // Pushing the menu state into the player profiles. Changes still need a
    // GameEngine()->load_setting() to reach a running game.
    void ApplyLayout(int profileIndex, CGamepadMapping& mapping);
    bool IsLayoutAction(int action); // set by ApplyLayout
    void ApplyController(int player);
    void ApplyPlayer(int player);     // the person there: look, buttons, name, armor, HUD
    void ApplyPlayerTeam(int player); // only for a player in the match (below the player count)
    // Lays the person in a seat over a copy of an MCC profile: the one place that knows what of it is theirs.
    void Dress(int player, CUserProfile& profile);
    // Someone else sits there now.
    void SeatChanged(int player);
    void SetHud(int player, const MCC::Hud::PlayerHud& hud); // their HUD, and in place
    // atGameStart sets the splitscreen override from the player count; a menu
    // change only ever turns it on, as a lone player may still want it.
    void ApplySplitscreen(bool atGameStart);
    // Team changes: Halo 4 and H2A apply a team change even when the mode
    // has no teams, which drops the player from a free-for-all match and ends
    // it ("-1th" place). They get none from here; the other games get them all.
    void ApplyAll(bool atGameStart);
    // The running game is one of those two, where menus don't offer a team change.
    bool TeamChangeLeavesMatch();
    // Profiles chosen since the last game go to their usual team. While no game runs.
    void TakeUsualTeams();

    // Any thread:
    bool HasProfile(int player);
    bool SharesPlayerOne(int player); // a guest, while guests take player 1's look and controls
    void ShareGuests(bool on);

    // ---- profiles (Profiles.cpp). Changing who sits where doesn't save or reload the running game.
    using ProfileList = std::vector<std::unique_ptr<Profile>>;
    const ProfileList& People(); // last used first
    int SeatOfProfile(const Profile& profile); // or -1
    // `player` becomes this profile, null: a guest. Someone else who has it swaps seats with them.
    void Choose(int player, Profile* profile);
    void Create(int player, const std::string& name, const std::string& tag); // with their settings of now
    void Delete(Profile& profile); // file and all; whoever has it becomes a guest
    // A person's tag, in all their games.
    void SetTag(Person& person, const std::string& tag);
    bool NameTaken(const std::string& name, const Profile* but = nullptr);
    std::string SuggestTag(const std::string& name);
    // What to call who sits there: "Player 2" for a guest without a name; and a word of four letters at most.
    std::string SeatName(int player);
    std::string SeatTag(int player);
    constexpr int kLongestName = 12, kLongestTag = 4;
    // MenuSettings' own
    void LoadProfiles();
    void SaveProfiles();

    // Button layouts. The last one can't be deleted, and players on a
    // deleted one fall back to the first one.
    static constexpr int k_layoutActionCount = 14;
    const char* LayoutActionName(int action);
    CGamepadMapping::eButton& LayoutButton(ControllerProfileMapping& buttons, int action);
    int AddLayout(const std::string& name, const ControllerProfileMapping& buttons);
    void DeleteLayout(int index);
    void ReapplyLayout(int index); // to every player using it
    // Back to the buttons it started with: its built-in profile's (including
    // alpha_ring_menu.cfg overrides), or Default's for a profile made in the menu.
    void ResetLayout(int index);

    // Per-player, per-game armor picked in the advanced menu. The running
    // game's is laid over whatever profile the game hands that player
    // (player 1's copy at game start, Reach's live sync of it, or the game's
    // own profile), so it survives those copies and game restarts.
    std::vector<int>& Armor(int player, int game);   // the values, unset ones below 0
    int ArmorValueIndex(int CUserProfile::* field);  // a field's place in it, -1 if not armor
    int ArmorServiceTagIndex();                      // the first ServiceTag character's place
    std::vector<int> EmptyArmor();                   // all unset
    const char* ArmorValueName(int index);           // for a file; null: not armor
    bool HasArmor(int player);                       // any set for the running game
    bool HasArmor(int player, int game);
    void ClearArmor(int player, int game);
    void ApplyArmor(int player, CUserProfile& profile); // the running game's set fields

    // Characters. Saving under an existing name replaces that record.
    std::string CharacterName(std::string playerName); // "{PlayerName}'s Character"
    // A player's armor for `game`, saved as a character of that game.
    int SaveCharacter(const std::string& name, int game, const std::vector<int>& armor, const std::string& playerName);
    // Makes the character the player's armor for its game; a guest also takes the name it was saved with.
    void LoadCharacter(int index, int player);
    void DeleteCharacter(int index);
}
