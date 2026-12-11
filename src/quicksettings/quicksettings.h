#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QSlider;

namespace sakhr {

class SettingsStore;

// The quick settings popup: the two switches the plan cares about (effects and
// weak-device mode) and the transparency slider. It writes straight into
// SettingsStore, so the panel and the menus follow without a restart.
class QuickSettings : public QWidget
{
    Q_OBJECT

public:
    explicit QuickSettings(SettingsStore *settings, QWidget *parent = nullptr);

    void popUp(const QRect &panelGeometry, bool animated = true);
    void setCaptureMode(bool on);

private:
    void buildUi();
    void refreshStyle();
    void syncFromSettings();

    SettingsStore *m_settings = nullptr;
    QWidget *m_body = nullptr;
    QCheckBox *m_effects = nullptr;
    QCheckBox *m_weak = nullptr;
    QSlider *m_transparency = nullptr;
    QLabel *m_transparencyValue = nullptr;
};

} // namespace sakhr
