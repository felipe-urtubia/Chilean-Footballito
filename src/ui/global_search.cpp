#include "ui/global_search.h"

#include "engine/models.h"

#include <algorithm>
#include <sstream>
#include <string_view>

namespace global_search {

Career* PlayerSearchEngine::g_career = nullptr;

void PlayerSearchEngine::initialize(Career* career) {
    g_career = career;
}

bool PlayerSearchEngine::isInitialized() {
    return g_career != nullptr;
}

namespace {

// Solo se normaliza la clave de busqueda. La ficha, las operaciones y las partidas
// conservan el nombre del jugador y el del club tal como se cargaron.
std::string searchKey(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = text[i];
        if (c == 0xc3 && i + 1 < text.size()) {
            // UTF-8 de U+00C0 a U+00FF. Los dos bloques de 32 letras comparten
            // las vocales acentuadas, la cedilla y la ene con tilde.
            constexpr std::string_view base = "aaaaaa c" "eeeeiiii" " nooooo " "ouuuuy  ";
            const unsigned char next = text[i + 1];
            if (next >= 0x80 && next <= 0xbf && base[next & 31] != ' ') {
                result += base[next & 31];
                ++i;
                continue;
            }
        }
        if (c == 0xcc && i + 1 < text.size()) {
            // Los teclados tambien pueden enviar la tilde separada de la vocal.
            const unsigned char mark = text[i + 1];
            if ((mark >= 0x80 && mark <= 0x83) || mark == 0x88 || mark == 0xa7) {
                ++i;
                continue;
            }
        }
        if (c == '\'') continue;
        if (c == 0xe2 && text.substr(i, 3) == u8"\u2019") {
            i += 2;
            continue;
        }
        if (c == '-' || c == '.' || c == '_') result += ' ';
        else if (c >= 'A' && c <= 'Z') result += static_cast<char>(c - 'A' + 'a');
        else result += text[i];
    }
    return result;
}

std::vector<std::string> searchTerms(const std::string& query) {
    std::istringstream input(searchKey(query));
    std::vector<std::string> terms;
    for (std::string term; input >> term;) terms.push_back(term);
    return terms;
}

bool matchesAll(const std::vector<std::string>& terms, std::string_view club,
                std::string_view player = {}) {
    return std::all_of(terms.begin(), terms.end(), [&](const std::string& term) {
        // En consultas compuestas, una inicial o cifra debe empezar una palabra.
        // Asi "Equipo 1" no incluye al jugador P1 de todos los equipos.
        const auto contains = [&](std::string_view field) {
            for (auto pos = field.find(term); pos != std::string_view::npos; pos = field.find(term, pos + 1)) {
                if (terms.size() == 1 || term.size() > 2 || pos == 0 || field[pos - 1] == ' ') return true;
            }
            return false;
        };
        return contains(club) || contains(player);
    });
}

SearchResult resultFor(const Team& team, const Player& player) {
    return {player.name, team.name, player.position, player.age, player.skill, player.value};
}

}  // namespace

std::vector<SearchResult> PlayerSearchEngine::search(const std::string& query) {
    std::vector<SearchResult> results;
    if (!g_career || query.empty()) return results;
    const auto terms = searchTerms(query);
    if (terms.empty()) return results;

    for (const auto& team : g_career->allTeams) {
        const auto club = searchKey(team.name);
        const bool entireClub = matchesAll(terms, club);
        for (const auto& player : team.players) {
            if (entireClub || matchesAll(terms, club, searchKey(player.name))) {
                results.push_back(resultFor(team, player));
            }
        }
    }

    // Fichajes filtra, ordena y pagina despues de descartar jugadores no disponibles.
    return results;
}

std::vector<SearchResult> PlayerSearchEngine::searchByPosition(const std::string& position) {
    std::vector<SearchResult> results;
    if (!g_career) return results;
    const auto key = searchKey(position);
    for (const auto& team : g_career->allTeams) {
        for (const auto& player : team.players) {
            if (searchKey(player.position).find(key) != std::string::npos) {
                results.push_back(resultFor(team, player));
            }
        }
    }

    return results;
}

std::vector<SearchResult> PlayerSearchEngine::searchByClub(const std::string& clubName) {
    std::vector<SearchResult> results;
    if (!g_career) return results;
    const auto terms = searchTerms(clubName);
    if (!clubName.empty() && terms.empty()) return results;
    for (const auto& team : g_career->allTeams) {
        if (matchesAll(terms, searchKey(team.name))) {
            for (const auto& player : team.players) {
                results.push_back(resultFor(team, player));
            }
        }
    }

    return results;
}

}  // namespace global_search
