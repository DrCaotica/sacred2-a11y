#include "directions.h"
#include "config.h"
#include "lang.h"
#include "world.h"

#include <cmath>
#include <format>

void Directions::relative(double dx, double dy, double& forward, double& right)
{
    double c = 1;
    double s = 0;
    if (!World::camera(c, s))
    {
        c = 1;
        s = 0;
    }
    forward = dx * -s + dy * c;
    right = dx * c + dy * s;
}

namespace
{
    struct Word
    {
        const char* de;
        const char* en;
    };

    // Clockwise from ahead.
    const Word kRelative[] = {
        {L10N("vorn", "ahead")},
        {L10N("rechts vorn", "ahead right")},
        {L10N("rechts", "right")},
        {L10N("rechts hinten", "behind right")},
        {L10N("hinten", "behind")},
        {L10N("links hinten", "behind left")},
        {L10N("links", "left")},
        {L10N("links vorn", "ahead left")},
    };

    // Clockwise from north.
    const Word kCompass[] = {
        {L10N("Norden", "north")},
        {L10N("Nordosten", "north-east")},
        {L10N("Osten", "east")},
        {L10N("Südosten", "south-east")},
        {L10N("Süden", "south")},
        {L10N("Südwesten", "south-west")},
        {L10N("Westen", "west")},
        {L10N("Nordwesten", "north-west")},
    };
}

std::string Directions::word(double forward, double right)
{
    const double deg = std::atan2(right, forward) * 180.0 / 3.14159265358979;
    const int sector = (static_cast<int>(std::floor((deg + 22.5) / 45.0)) % 8 + 8) % 8;
    return Lang::tr(kRelative[sector].de, kRelative[sector].en);
}

std::string Directions::compass(double dx, double dy)
{
    const double deg = std::atan2(dx, dy) * 180.0 / 3.14159265358979;   // 0 north, 90 east
    const int sector = (static_cast<int>(std::floor((deg + 22.5) / 45.0)) % 8 + 8) % 8;
    return Lang::tr(kCompass[sector].de, kCompass[sector].en);
}

std::string Directions::of(double dx, double dy)
{
    if (Config::settings.compass)
    {
        return compass(dx, dy);
    }
    double f = 0;
    double r = 0;
    relative(dx, dy, f, r);
    return word(f, r);
}

std::string Directions::facing()
{
    double c = 0;
    double s = 0;
    if (!World::camera(c, s))
    {
        return {};
    }
    return compass(-s, c);   // the view on the ground is (-sin, cos)
}

std::string Directions::distance(double units)
{
    const double m = units / World::kUnitsPerMetre;
    if (m < 2)
    {
        return Lang::tr("hier", "here");
    }
    if (m >= 1000)
    {
        return Lang::format(Lang::tr("{} Kilometer", "{} kilometres"), Lang::number(m / 1000, 1));
    }
    const int step = m < 20 ? 1 : m < 200 ? 5 : 10;
    const int rounded = static_cast<int>(std::lround(m / step) * step);
    return Lang::format(Lang::plural(rounded, "{} Meter", "{} metre", "{} Meter", "{} metres"), rounded);
}

std::string Directions::place(double dx, double dy)
{
    const double d = std::hypot(dx, dy);
    if (d / World::kUnitsPerMetre < 2)
    {
        return distance(d);
    }
    return of(dx, dy) + ", " + distance(d);
}
