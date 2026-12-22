#include "engine/player_identity.h"
#include "engine/models.h"
#include "utils/utils.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <sstream>

namespace player_identity {
using namespace std;
namespace {
struct Position { const char *code, *group, *label, *source; };
constexpr Position roles[] = {
    {"ARQ","ARQ","Arquero","goalkeeper"}, {"DEF","DEF","Defensa","defensa"},
    {"DFC","DEF","Defensa central","centre back"}, {"LD","DEF","Lateral derecho","right back"},
    {"LI","DEF","Lateral izquierdo","left back"}, {"MED","MED","Mediocampista","volante"},
    {"MCD","MED","Pivote","holding midfield"}, {"MC","MED","Mediocentro","central midfield"},
    {"MCO","MED","Mediapunta","attacking midfield"}, {"MD","MED","Volante derecho","right midfield"},
    {"MI","MED","Volante izquierdo","left midfield"}, {"DEL","DEL","Delantero","delantero"},
    {"ED","DEL","Extremo derecho","right winger"}, {"EI","DEL","Extremo izquierdo","left winger"},
    {"SD","DEL","Segundo delantero","second striker"}, {"DC","DEL","Delantero centro","centre forward"}
};
const Position* lookup(const string& code) {
    for (const auto& r : roles) if (r.code == code) return &r;
    return nullptr;
}
bool endsWithRole(const string& raw, const string& role) {
    return raw == role || (raw.size() > role.size() &&
        raw.compare(raw.size()-role.size()-1,role.size()+1," "+role)==0);
}
}

string positionCode(const string& raw) {
    if (lookup(raw)) return raw;
    string text = toLower(trim(raw));
    replace(text.begin(), text.end(), '-', ' ');
    if (endsWithRole(text, "defensive midfield")) return "MCD";
    if (endsWithRole(text, "center back")) return "DFC";
    if (endsWithRole(text, "center forward")) return "DC";
    if (endsWithRole(text, "portero")) return "ARQ";
    for (const auto& r : roles) {
        if (endsWithRole(text,r.source) || endsWithRole(text,toLower(r.label))) return r.code;
    }
    return {};
}

string positionName(const string& code) {
    const auto* role = lookup(code);
    return role ? role->label : code;
}
string broadPosition(const string& code) {
    const auto* role = lookup(code);
    return role ? role->group : string{};
}
vector<string> choices(const string& broad) {
    vector<string> codes;
    for (const auto& r : roles) if (broad.empty() || r.group==broad) codes.push_back(r.code);
    return codes;
}

string country(const string& raw) {
    const auto key = toLower(trim(raw));
    if (key.empty() || key=="n/a" || key=="-" || key=="unknown") return {};
    static constexpr pair<const char*,const char*> nations[] = {
        {"chi","Chile"},{"chl","Chile"},{"cl","Chile"},{"arg","Argentina"},{"ar","Argentina"},
        {"uru","Uruguay"},{"ury","Uruguay"},{"uy","Uruguay"},{"par","Paraguay"},{"pry","Paraguay"},
        {"bra","Brasil"},{"brazil","Brasil"},{"bol","Bolivia"},{"per","Perú"},{"peru","Perú"},
        {"ecu","Ecuador"},{"ven","Venezuela"},{"col","Colombia"},{"esp","España"},{"spain","España"},
        {"mex","México"},{"mexico","México"},{"usa","Estados Unidos"},{"ita","Italia"},{"fra","Francia"},
        {"ger","Alemania"},{"ale","Alemania"},{"por","Portugal"},{"pan","Panamá"}
    };
    for (auto& entry : nations) if (key == entry.first || key == toLower(entry.second)) return entry.second;
    return trim(raw);
}

void readProfile(Player& p, const string& raw, const string& number, const string& nation) {
    const auto role=positionCode(raw);
    p.specificPosition = broadPosition(role)==p.position ? role : p.position;
    p.nationality = country(nation);
    string value=trim(number);
    if (!value.empty() && value[0]=='#') value.erase(0,1);
    int n=0;
    const auto result=from_chars(value.data(),value.data()+value.size(),n);
    p.shirtNumber = result.ec==errc{} && result.ptr==value.data()+value.size() && n>0 && n<=99 ? n : 0;
    p.automaticShirt = p.shirtNumber==0;
}

void registerClub(Player& p, const string& club, int season) {
    if (club.empty()) return;
    if (p.clubHistory.empty() && p.onLoan && !p.parentClub.empty() && p.parentClub!=club)
        p.clubHistory.push_back({p.parentClub,0,false});
    if (p.clubHistory.empty() || p.clubHistory.back().club!=club || p.clubHistory.back().loan!=p.onLoan)
        p.clubHistory.push_back({club,season,p.onLoan});
    if (broadPosition(p.specificPosition)!=p.position) p.specificPosition=p.position;
}

string history(const Player& p) {
    ostringstream out;
    for (auto it=p.clubHistory.rbegin(); it!=p.clubHistory.rend(); ++it) {
        if (it!=p.clubHistory.rbegin()) out << "\r\n";
        if (it->season>0) out << "T" << it->season << "   ";
        out << it->club;
        if (it->loan) out << "  (cesión)";
        if (it==p.clubHistory.rbegin()) out << "  ·  Actual";
    }
    return out.str();
}

bool available(const Team& team,const Player& p,int n) {
    return n>=1 && n<=99 && none_of(team.players.begin(),team.players.end(),
        [&](const Player& other){return &other!=&p && other.shirtNumber==n;});
}
int nextNumber(const Team& team) {
    array<bool,100> used{};
    for (const auto& p : team.players)
        if (p.shirtNumber>0 && p.shirtNumber<=99) used[p.shirtNumber]=true;
    for (int n=1;n<=99;++n) if (!used[n]) return n;
    return 0;
}

// Reservar primero todos los números publicados, aunque aparezcan al final de la lista.
void reserveNumbers(Team& team,const vector<int>& requested) {
    array<bool,100> used{};
    for (size_t i=0;i<team.players.size();++i) {
        auto& p=team.players[i];
        const int n=i<requested.size()?requested[i]:0;
        p.automaticShirt=n<1 || n>99 || used[n];
        p.shirtNumber=p.automaticShirt ? 0 : n;
        used[p.shirtNumber]=true;
    }
    for (auto& p:team.players) if (!p.shirtNumber) p.shirtNumber=nextNumber(team);
}

bool edit(Team& team,Player& player,int number,const string& primary,const vector<string>& secondary) {
    if (!available(team,player,number) || !lookup(primary) || broadPosition(primary)!=player.position ||
        none_of(team.players.begin(),team.players.end(),[&](const Player& p){return &p==&player;})) return false;
    vector<string> checked;
    for (const auto& role:secondary) {
        if (!lookup(role) || role==primary || find(checked.begin(),checked.end(),role)!=checked.end()) return false;
        checked.push_back(role);
    }
    if (player.shirtNumber!=number) player.automaticShirt=false;
    player.shirtNumber=number;
    player.specificPosition=primary;
    player.secondaryPositions=checked;
    player.positionsEdited=true;
    return true;
}

int kicker(const Team& team,const vector<int>& lineup,const string& preferred) {
    int best=-1;
    for (int i:lineup) {
        if (i<0 || i>=static_cast<int>(team.players.size())) continue;
        const auto& p=team.players[i];
        if (!preferred.empty() && p.name==preferred) return i;
        if (p.position=="ARQ") continue;
        if (best<0 || p.setPieceSkill>team.players[best].setPieceSkill) best=i;
    }
    return best;
}
} // namespace player_identity
