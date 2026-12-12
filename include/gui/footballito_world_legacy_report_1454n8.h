#pragma once

// FOOTBALLITO_WORLD_LEGACY_REPORT_1454N8
// Solo interpretar cifras que aparecen explicitamente
// en las lineas originales del informe del partido.

#include <regex>
#include <string>
#include <vector>

namespace footballito_world_legacy_report_1454n8 {

struct Stats {
    bool hasShotsOnTarget = false;
    bool hasXg = false;

    int homeShotsOnTarget = 0;
    int awayShotsOnTarget = 0;

    int homeXgTenths = 0;
    int awayXgTenths = 0;

    std::string homeXgLabel;
    std::string awayXgLabel;
};

inline int hundredths(const std::string& text) {
    const std::size_t dot = text.find('.');
    const int whole = std::stoi(text.substr(0, dot));
    const std::string fraction = text.substr(dot + 1);

    const int fractional = std::stoi(fraction) *
        (fraction.size() == 1 ? 10 : 1);

    return whole * 100 + fractional;
}

inline Stats parse(
    const std::vector<std::string>& lines,
    int expectedHomeShots,
    int expectedAwayShots
) {
    Stats output{};

    // Exigir el formato producido por el motor,
    // incluyendo los tiros totales para validar
    // el orden local/visitante.
    static const std::regex shotsPattern(
        R"(^\s*Estadisticas:\s*Tiros\s+([0-9]{1,3})\s*-\s*([0-9]{1,3})\s*,\s*Tiros al arco\s+([0-9]{1,3})\s*-\s*([0-9]{1,3}))",
        std::regex::icase
    );

    // El motor registra el xG con hasta dos decimales.
    static const std::regex xgPattern(
        R"(^\s*Clima:.*\|\s*xG\s+([0-9]{1,2}\.[0-9]{1,2})\s*-\s*([0-9]{1,2}\.[0-9]{1,2})\s*$)",
        std::regex::icase
    );

    int shotsMatches = 0;
    int xgMatches = 0;

    for (const std::string& line : lines) {
        std::smatch match;

        if (std::regex_search(line, match, shotsPattern)) {
            ++shotsMatches;

            const int totalHome = std::stoi(match[1].str());
            const int totalAway = std::stoi(match[2].str());
            const int targetHome = std::stoi(match[3].str());
            const int targetAway = std::stoi(match[4].str());

            if (totalHome == expectedHomeShots &&
                totalAway == expectedAwayShots &&
                targetHome <= totalHome &&
                targetAway <= totalAway) {

                output.homeShotsOnTarget = targetHome;
                output.awayShotsOnTarget = targetAway;
                output.hasShotsOnTarget = true;
            }
        }

        if (std::regex_search(line, match, xgPattern)) {
            ++xgMatches;

            const std::string home = match[1].str();
            const std::string away = match[2].str();

            const int home100 = hundredths(home);
            const int away100 = hundredths(away);

            // Rechazar valores fuera de un limite prudente.
            if (home100 <= 3000 && away100 <= 3000) {
                output.homeXgTenths = (home100 + 5) / 10;
                output.awayXgTenths = (away100 + 5) / 10;

                output.homeXgLabel = home;
                output.awayXgLabel = away;
                output.hasXg = true;
            }
        }
    }

    // Si existen varias versiones del mismo dato,
    // no elegir arbitrariamente una de ellas.
    if (shotsMatches != 1) {
        output.hasShotsOnTarget = false;
    }

    if (xgMatches != 1) {
        output.hasXg = false;
    }

    return output;
}

}