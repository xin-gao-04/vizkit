#pragma once

#include <QString>
#include <QVector>
#include <vizkit/fluent/FluentIcons.h>
#include <functional>

class QVBoxLayout;

namespace gallery {

struct Category
{
    const char* name;
    vizkit::fluent::FluentIcons::Id icon;
};

struct GalleryPage
{
    const char* id;
    const char* category;
    const char* name;
    const char* description;
    vizkit::fluent::FluentIcons::Id icon;
    std::function<void(QVBoxLayout*)> factory;
    const char* keywords = "";
};

const QVector<Category>& categories();
const QVector<GalleryPage>& pages();
QVector<GalleryPage> desktopPages();
QVector<GalleryPage> chartPages();
void propertyGrids(QVBoxLayout* page);
void logConsole(QVBoxLayout* page);

void windowChrome(QVBoxLayout* page);

void unitInputs(QVBoxLayout* page);

void dockLayouts(QVBoxLayout* page);

QVBoxLayout* samplePanel(QVBoxLayout* page, const QString& heading, const QString& caption = QString());
void comboBoxes(QVBoxLayout* page);
void autoCompletes(QVBoxLayout* page);
void treeViews(QVBoxLayout* page);
void dataGrids(QVBoxLayout* page);
void listViews(QVBoxLayout* page);
void pagination(QVBoxLayout* page);
void emptyStates(QVBoxLayout* page);
void skeletons(QVBoxLayout* page);

} // namespace gallery
