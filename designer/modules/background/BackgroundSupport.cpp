#include "modules/background/BackgroundSupport.hpp"

#include <algorithm>
#include <string>

namespace vstg::designer::backgroundeditor
{
    QString displayName(const vstg::data::Background &background, const QString &locale)
    {
        QString name = QString::fromStdString(background.name.resolve(locale.toStdString())).trimmed();
        if (name.isEmpty())
        {
            name = QString::fromStdString(background.name.resolve("en")).trimmed();
        }
        if (name.isEmpty()) { name = QString::fromStdString(background.id); }
        return name;
    }

    QColor toQColor(const vstg::Color &color)
    {
        const auto channel = [](float value) { return std::clamp(value, 0.0f, 1.0f); };
        return QColor::fromRgbF(channel(color.r), channel(color.g), channel(color.b), channel(color.a));
    }

    vstg::Color toColor(const QColor &color)
    {
        const QColor rgb = color.toRgb();
        return vstg::Color{
            static_cast<float>(rgb.redF()), static_cast<float>(rgb.greenF()),
            static_cast<float>(rgb.blueF()), static_cast<float>(rgb.alphaF())
        };
    }

    float hash01(std::uint32_t seed)
    {
        std::uint32_t value = seed + 0x9E3779B9u;
        value ^= value >> 16u;
        value *= 0x7FEB352Du;
        value ^= value >> 15u;
        value *= 0x846CA68Bu;
        value ^= value >> 16u;
        return static_cast<float>(value & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
    }
} // namespace vstg::designer::backgroundeditor
