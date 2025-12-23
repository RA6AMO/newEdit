#pragma once

#include <QDialog>
#include <QImage>

#include "ui_ImgView.h"

class QGraphicsScene;
class QGraphicsPixmapItem;

/**
 * @class ImgView
 * @brief Диалог для просмотра изображений с масштабированием и перемещением
 *
 * Использует архитектуру Qt Graphics Framework:
 * - QGraphicsView (graphicsView из .ui) - виджет, отображающий сцену
 * - QGraphicsScene (m_scene) - контейнер для графических элементов
 * - QGraphicsPixmapItem (m_item) - элемент сцены с изображением
 *
 * Функциональность:
 * - Zoom колесом мыши (с ограничениями min/max)
 * - Pan "рукой" (перетаскивание изображения мышью)
 * - Double-click ЛКМ: переключение Fit-to-window ↔ 100% (1:1)
 * - Автоматический пересчёт Fit при изменении размера окна (если не было ручного зума)
 */
class ImgView final : public QDialog, private Ui::DialogImgView
{
    Q_OBJECT
public:
    explicit ImgView(QWidget* parent = nullptr);
    explicit ImgView(const QImage& image, QWidget* parent = nullptr);

    void setImage(const QImage& image);

    // Удобный статический вход: из onShowFullImage() просто вызываете showModal(...)
    static void showModal(QWidget* parent,
                          const QImage& image,
                          const QString& title = QStringLiteral("Просмотр изображения"));

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void showEvent(QShowEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    void ensureScene();
    void fitImageIfNeeded();
    void setFitMode(bool fit);
    void set100PercentMode();

private:
    QGraphicsScene* m_scene = nullptr;        // Графическая сцена - контейнер для элементов
    QGraphicsPixmapItem* m_item = nullptr;     // Элемент сцены, содержащий изображение

    QImage m_image;
    bool m_hasImage = false;

    // Если пользователь уже зумил/двигал — не делаем auto-fit на resize/show
    // Это нужно, чтобы при изменении размера окна не сбрасывался выбранный пользователем масштаб
    bool m_userTransformed = false;

    // Режим отображения: true = Fit-to-window, false = 100% (1:1) или ручной zoom
    // Переключается двойным кликом или автоматически при ручном зуме
    bool m_fitMode = true;

    static constexpr double kMinScale = 0.05; // 5%
    static constexpr double kMaxScale = 20.0; // 2000%
};
