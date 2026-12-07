#pragma once

#include "GalleryPages.h"

#include <QWidget>

class QScrollArea;
class QGridLayout;
class QVBoxLayout;

namespace vizkit { namespace fluent {
class FluentButton;
class FluentNavigationView;
class FluentSearchBox;
}}

namespace gallery {

class GalleryWindow : public QWidget
{
public:
    explicit GalleryWindow(QWidget* parent = nullptr);
    bool captureAll(const QString& outputDirectory);
    bool captureTour(const QString& outputDirectory, const QString& clip = QString());

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void applyTheme();
    void openHome(const QString& category = QString());
    void openPage(const GalleryPage& page, bool keyboard = false);
    void openSettings();
    QVBoxLayout* replaceContent();
    void selectNavigation(const QString& category);
    void syncThemeButtons();
    void cycleAccent();
    void reflowTiles();

    QScrollArea* scroll_;
    vizkit::fluent::FluentNavigationView* navigation_;
    vizkit::fluent::FluentSearchBox* search_;
    vizkit::fluent::FluentButton* accent_;
    QVector<vizkit::fluent::FluentButton*> themeButtons_;
    QVector<QGridLayout*> tileGrids_;
    const GalleryPage* firstResult_ = nullptr;
    int visibleCards_ = 0;
    int tileColumns_ = 0;
    int accentIndex_ = 0;
};

} // namespace gallery
