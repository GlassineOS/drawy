/*
 * SPDX-FileCopyrightText: 2026 Laurent Montel <montel@kde.org>
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "aboutdata.hpp"
#include "config-drawy.hpp"
#include <KLocalizedString>
using namespace Qt::Literals::StringLiterals;
AboutData::AboutData()
    : KAboutData(u"drawy"_s,
                 u"Drawy Ink"_s,
                 QStringLiteral(DRAWY_VERSION),
                 i18n("Your handy, infinite  brainstorming tool!"),
                 KAboutLicense::GPL_V3,
                 i18nc("Copyright text, keep the © symbol and the en dash for "
                       "the year range",
                       "© 2025–%1 Drawy authors",
                       u"2026"_s))
{
    // GlassineOS' fork: its bugs are not KDE's
    setProductName("drawy"_ba);
    setOrganizationDomain("glassine.org"_ba);
    setDesktopFileName(u"org.glassine.DrawyInk"_s);
    setHomepage(u"https://github.com/GlassineOS/drawy"_s);
    setBugAddress("https://github.com/GlassineOS/drawy/issues"_ba);
}
