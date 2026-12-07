#pragma once

#include <QMenuBar>

namespace vizkit { namespace fluent {

class FluentMenu;

class FluentMenuBar : public QMenuBar
{
    Q_OBJECT
public:
    explicit FluentMenuBar(QWidget* parent = nullptr);
    using QMenuBar::addMenu;
    FluentMenu* addMenu(const QString& title);
};

}} // namespace vizkit::fluent
