// image://icon/<ime>  — ikonice iz teme ikonica (ili putanja do slike).
#pragma once

#include <QQuickImageProvider>

namespace wp {

class IconProvider : public QQuickImageProvider
{
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};

// Tema ikonica: config → GTK podešavanje → prva instalirana poznata tema.
void setupIconTheme(const QString &fromConfig);

}  // namespace wp
