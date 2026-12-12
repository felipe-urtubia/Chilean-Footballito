#pragma once

namespace footballito_calendar {

struct Date {
    int year = 2026;
    int month = 1;
    int day = 30;
};

inline bool isLeapYear(int year) {
    return year % 4 == 0 &&
           (year % 100 != 0 || year % 400 == 0);
}

inline int daysInMonth(int year, int month) {
    if (year < 1 || year > 9999 ||
        month < 1 || month > 12) {
        return 0;
    }

    const int days[12] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    if (month == 2 && isLeapYear(year)) {
        return 29;
    }

    return days[month - 1];
}

inline bool isValidDate(const Date& date) {
    const int limit =
        daysInMonth(date.year, date.month);

    return limit > 0 &&
           date.day >= 1 &&
           date.day <= limit;
}

// Devuelve 1=lunes, ..., 7=domingo.
// Calendario gregoriano.
inline int dayOfWeek(const Date& date) {
    if (!isValidDate(date)) {
        return 0;
    }

    const int offsets[12] = {
        0, 3, 2, 5, 0, 3,
        5, 1, 4, 6, 2, 4
    };

    int year = date.year;

    if (date.month < 3) {
        --year;
    }

    const int sundayBased =
        (year + year / 4 - year / 100 +
         year / 400 + offsets[date.month - 1] +
         date.day) % 7;

    return sundayBased == 0 ? 7 : sundayBased;
}

inline bool advanceOneDay(Date& date) {
    if (!isValidDate(date)) {
        return false;
    }

    if (date.year == 9999 &&
        date.month == 12 &&
        date.day == 31) {
        return false;
    }

    if (date.day < daysInMonth(
            date.year, date.month)) {
        ++date.day;
        return true;
    }

    date.day = 1;

    if (date.month < 12) {
        ++date.month;
    } else {
        date.month = 1;
        ++date.year;
    }

    return true;
}

}  // namespace footballito_calendar
