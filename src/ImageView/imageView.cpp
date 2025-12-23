/**
 * @file imageView.cpp
 * @brief Реализация диалога просмотра изображений ImgView
 *
 * Ключевые моменты архитектуры:
 * - Масштабирование применяется к QGraphicsView (меняется "камера"), а не к самому item
 *   Это позволяет иметь много элементов на сцене и одинаково работать с любыми трансформациями
 * - eventFilter перехватывает события на viewport (внутренний виджет view), где реально происходят
 *   события мыши (wheel, mouse)
 * - m_userTransformed и m_fitMode работают вместе: auto-fit срабатывает только если оба флага
 *   позволяют (пользователь не трансформировал И мы в Fit режиме)
 */

#include "ImageView/ImgView.h"

#include <QGraphicsScene>
#include <QGraphicsPixmapItem>
#include <QWheelEvent>
#include <QMouseEvent>
#include <QShowEvent>
#include <QResizeEvent>
#include <QPainter>

#include <cmath>

ImgView::ImgView(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);
    ensureScene();
}

ImgView::ImgView(const QImage& image, QWidget* parent)
    : ImgView(parent)
{
    setImage(image);
}

void ImgView::showModal(QWidget* parent, const QImage& image, const QString& title)
{
    if (image.isNull())
        return;

    ImgView dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setImage(image);
    dlg.exec();
}

void ImgView::ensureScene()
{
    if (m_scene)
        return;

    m_scene = new QGraphicsScene(this);
    graphicsView->setScene(m_scene);

    graphicsView->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    graphicsView->setDragMode(QGraphicsView::ScrollHandDrag);

    // "прилипание" под мышью при зуме/ресайзе
    // При зуме колесом центр масштабирования будет под курсором (удобнее)
    graphicsView->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    graphicsView->setResizeAnchor(QGraphicsView::AnchorUnderMouse);

    // viewport - это внутренний виджет QGraphicsView, где реально происходит отрисовка
    // События мыши (wheel, mouse) приходят именно на viewport, поэтому фильтр ставим на него
    graphicsView->viewport()->installEventFilter(this);
}

void ImgView::setImage(const QImage& image)
{
    ensureScene();

    m_image = image;
    m_hasImage = !m_image.isNull();
    m_userTransformed = false;
    m_fitMode = true; // всегда начинаем с Fit режима

    m_scene->clear();
    m_item = nullptr;

    if (!m_hasImage)
        return;

    // QImage - формат в памяти (удобен для обработки)
    // QPixmap - формат для отображения на экране (оптимизирован для GPU)
    // Конвертируем QImage -> QPixmap для добавления в сцену
    const QPixmap pm = QPixmap::fromImage(m_image);
    m_item = m_scene->addPixmap(pm);
    m_item->setTransformationMode(Qt::SmoothTransformation); // сглаживание при масштабировании

    m_scene->setSceneRect(pm.rect());

    // стартово "вписываем" и сбрасываем трансформацию
    graphicsView->resetTransform();
    graphicsView->fitInView(m_item, Qt::KeepAspectRatio);
}

bool ImgView::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != graphicsView->viewport())
        return QDialog::eventFilter(watched, event);

    if (!m_item)
        return QDialog::eventFilter(watched, event);

    // Обработка двойного клика для переключения Fit ↔ 100%
    if (event->type() == QEvent::MouseButtonDblClick) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton) {
            if (m_fitMode) {
                // Переключаемся с Fit на 100%
                set100PercentMode();
            } else {
                // Переключаемся с 100% на Fit
                setFitMode(true);
            }
            me->accept();
            return true;
        }
    }

    // Обработка колеса мыши для zoom
    if (event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);

        // Если хотите zoom только с Ctrl — раскомментируйте:
        // if (!(we->modifiers() & Qt::ControlModifier)) return false;

        const int delta = we->angleDelta().y();
        if (delta == 0)
            return QDialog::eventFilter(watched, event);

        constexpr double stepFactor = 1.15; // коэффициент увеличения за один "щелчок" колеса
        const double steps = delta / 120.0; // стандарт мыши: один "щелчок" = 120 единиц
        const double factor = std::pow(stepFactor, steps); // итоговый коэффициент масштабирования

        // Получаем текущий масштаб из матрицы трансформации view
        // m11() - элемент матрицы по X (для равномерного масштабирования Y такой же)
        const double current = graphicsView->transform().m11();
        double next = current * factor;

        if (next < kMinScale) next = kMinScale;
        if (next > kMaxScale) next = kMaxScale;

        const double realFactor = next / current; // реальный коэффициент с учётом ограничений
        if (std::abs(realFactor - 1.0) > 1e-9) {
            // Масштабируем view (не сам item!) - это меняет "камеру", смотрящую на сцену
            graphicsView->scale(realFactor, realFactor);
            m_userTransformed = true; // запрещаем auto-fit при resize/show
            m_fitMode = false; // после ручного зума выходим из Fit режима
        }

        we->accept();
        return true;
    }

    return QDialog::eventFilter(watched, event);
}

void ImgView::showEvent(QShowEvent* e)
{
    QDialog::showEvent(e);
    fitImageIfNeeded();
}

void ImgView::resizeEvent(QResizeEvent* e)
{
    QDialog::resizeEvent(e);
    fitImageIfNeeded();
}

void ImgView::fitImageIfNeeded()
{
    if (!m_item)
        return;

    // Пересчитываем Fit только если выполняются оба условия:
    // 1. Пользователь НЕ трансформировал вручную (не зумил, не двигал)
    // 2. Мы находимся в Fit режиме (не в 100% или ручном zoom)
    // Это важно: если пользователь зумил до 200%, мы не должны сбрасывать его выбор
    // при изменении размера окна. Auto-fit работает только в "чистом" Fit режиме.
    if (!m_userTransformed && m_fitMode) {
        graphicsView->fitInView(m_item, Qt::KeepAspectRatio);
    }
}

void ImgView::setFitMode(bool fit)
{
    if (!m_item)
        return;

    m_fitMode = fit;

    if (fit) {
        // Переключаемся в Fit режим: вписываем изображение в окно с сохранением пропорций
        graphicsView->fitInView(m_item, Qt::KeepAspectRatio);
        // Разрешаем auto-fit при resize/show: теперь при изменении размера окна
        // изображение будет автоматически пересчитываться
        m_userTransformed = false;
    }
}

void ImgView::set100PercentMode()
{
    if (!m_item)
        return;

    // Переключаемся в 100% режим (масштаб 1:1, пиксель в пиксель)
    graphicsView->resetTransform(); // сбрасываем все трансформации
    graphicsView->scale(1.0, 1.0); // явно устанавливаем масштаб 1:1

    // Центрируем изображение по центру view (перемещает центр сцены в центр видимой области)
    graphicsView->centerOn(m_item);

    m_fitMode = false;
    // Запрещаем auto-fit при resize/show: если пользователь выбрал 100%,
    // мы не должны менять масштаб при изменении размера окна
    m_userTransformed = true;
}
