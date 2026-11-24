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

std::string Directions::word(double forward, double right)
{
    static const char* de[] = {"vorn", "rechts vorn", "rechts", "rechts hinten", "hinten", "links hinten", "links", "links vorn"};
    static const char* en[] = {"ahead", "ahead right", "right", "behind right", "behind", "behind left", "left", "ahead left"};
    const double deg = std::atan2(right, forward) * 180.0 / 3.14159265358979;
    const int sector = (static_cast<int>(std::floor((deg + 22.5) / 45.0)) % 8 + 8) % 8;
    return Lang::german() ? de[sector] : en[sector];
}

std::string Directions::compass(double dx, double dy)
{
    static const char* de[] = {"Norden", "Nordosten", "Osten", "Südosten", "Süden", "Südwesten", "Westen", "Nordwesten"};
    static const char* en[] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
    const double deg = std::atan2(dx, dy) * 180.0 / 3.14159265358979;   // 0 north, 90 east
    const int sector = (static_cast<int>(std::floor((deg + 22.5) / 45.0)) % 8 + 8) % 8;
    return Lang::german() ? de[sector] : en[sector];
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
        std::string km = std::format("{:.1f}", m / 1000);
        if (Lang::german())
        {
            km.replace(km.find('.'), 1, ",");
        }
        return km + " " + Lang::tr("Kilometer", "kilometres");
    }
    const int step = m < 20 ? 1 : m < 200 ? 5 : 10;
    const int rounded = static_cast<int>(std::lround(m / step) * step);
    return std::format("{} {}", rounded, Lang::tr("Meter", "metres"));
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
