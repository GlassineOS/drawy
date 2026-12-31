/*
 * SPDX-FileCopyrightText: 2026 GlassineOS contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#include <QObject>
#include <memory>

class ApplicationContext;
class GlassineInk;
class MainWindow;

// what the e-ink panel is told to draw; sending it takes a compositor
class GlassineInkTest : public QObject
{
    Q_OBJECT
public:
    explicit GlassineInkTest(QObject *parent = nullptr);
    ~GlassineInkTest() override;

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanupTestCase();

    void solidPenShouldBeAsWideAsDrawysStroke_data();
    void solidPenShouldBeAsWideAsDrawysStroke();
    void colorShouldBecomeGrey_data();
    void colorShouldBecomeGrey();
    void dashesShouldLieWhereAPenDrawsThem_data();
    void dashesShouldLieWhereAPenDrawsThem();

    void areaShouldLeaveOutTheBars();
    void brushShouldFollowToolPropertiesAndZoom();
    void penEndsShouldHaveTheirOwnTools();
    void contentShouldTellPanningFromPages();

private:
    std::unique_ptr<MainWindow> m_window;
    ApplicationContext *m_context{nullptr};
    GlassineInk *m_ink{nullptr};
};
