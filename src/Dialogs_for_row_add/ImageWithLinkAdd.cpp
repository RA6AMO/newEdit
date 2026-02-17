#include "Dialogs_for_row_add/ImageWithLinkAdd.h"
#include "Dialogs_for_row_add/DialogUiUtils.h"
#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QPixmap>
#include <QMetaType>
#include <QMessageBox>
#include <qpushbutton.h>
#include <qvariant.h>

namespace {
// Максимальная сторона (px) демонстрационного изображения, которое кладём в EditResult::additionalValue.
// Если исходное изображение уже <= этого размера по max(w,h), то кладём его без уменьшения.
static constexpr int DEMO_IMAGE_MAX_SIDE = 256;

static QImage makeDemoImage(const QImage& src)
{
    if (src.isNull()) {
        return QImage();
    }

    const int maxSide = qMax(src.width(), src.height());
    if (maxSide <= DEMO_IMAGE_MAX_SIDE) {
        return src;
    }

    return src.scaled(DEMO_IMAGE_MAX_SIDE,
                      DEMO_IMAGE_MAX_SIDE,
                      Qt::KeepAspectRatio,
                      Qt::SmoothTransformation);
}
} // namespace

ImageWithLinkAddDialog::ImageWithLinkAddDialog(QWidget* parent)
    : QDialog(parent)
{
    setupUi(this);

    // UI defaults
    smallDispaly->setAlignment(Qt::AlignCenter);
    smallDispaly->setText(QString());
    ShowErorr->setText(QString());
    ShowErorr->setStyleSheet("color: red;");

    connect(ShowImage, &QPushButton::clicked, this, &ImageWithLinkAddDialog::onShowFullImage);
    connect(BackBTN, &QPushButton::clicked, this, &ImageWithLinkAddDialog::onBackClicked);
    connect(CancelBTN, &QPushButton::clicked, this, &ImageWithLinkAddDialog::onCancelClicked);
    connect(NextBTN, &QPushButton::clicked, this, &ImageWithLinkAddDialog::onNextClicked);
    connect(ImageAdd, &QPushButton::clicked, this, &ImageWithLinkAddDialog::onImageAddClicked);
}

void ImageWithLinkAddDialog::onBackClicked()
{
    done(ResultPrev);
}

void ImageWithLinkAddDialog::onCancelClicked()
{
    reject();
}

void ImageWithLinkAddDialog::onNextClicked()
{
    // NULL (nullable): пропускаем подтверждения и просто выходим
    if (checkBox_Nullble->isVisible() && checkBox_Nullble->isChecked()) {
        done(ResultNext);
        return;
    }

    if (!m_hasValidImage) {
        QMessageBox mb(
            QMessageBox::Question,
            QStringLiteral("Подтверждение"),
            QStringLiteral("Не добавлять изображение?"),
            QMessageBox::Yes | QMessageBox::No,
            this
        );
        mb.setButtonText(QMessageBox::Yes, QStringLiteral("Да"));
        mb.setButtonText(QMessageBox::No, QStringLiteral("Нет"));
        if (mb.exec() != QMessageBox::Yes) {
            return;
        }
        clearError();
    }

    done(ResultNext);
}

void ImageWithLinkAddDialog::onImageAddClicked()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("Выберите изображение"),
        QString(),
        QStringLiteral("Изображения (*.png *.jpg *.jpeg *.bmp *.gif *.webp);;Все файлы (*.*)")
    );

    if (path.isEmpty()) {
        return;
    }

    lineEditPath->setText(path);
    loadAndValidateImage(path);
}

void ImageWithLinkAddDialog::onShowFullImage()
{
    ImgView::showModal(this, m_image);
}

void ImageWithLinkAddDialog::setError(const QString& message)
{
    ShowErorr->setText(message);
}

void ImageWithLinkAddDialog::clearError()
{
    ShowErorr->clear();
}

void ImageWithLinkAddDialog::clearPreview()
{
    smallDispaly->setPixmap(QPixmap());
    smallDispaly->setText(QString());
}

bool ImageWithLinkAddDialog::loadAndValidateImage(const QString& filePath)
{
    m_hasValidImage = false;
    m_image = QImage();
    m_imagePath.clear();
    clearPreview();

    const QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        setError(QStringLiteral("Файл не найден."));
        return false;
    }

    if (fi.size() > IMAGE_MAX_BYTES) {
        setError(QStringLiteral("Файл слишком большой (макс. 10 МБ)."));
        return false;
    }

    QImageReader reader(filePath);
    if (!reader.canRead()) {
        setError(QStringLiteral("Неверный формат файла (это не изображение)."));
        return false;
    }

    const QImage img = reader.read();
    if (img.isNull()) {
        setError(QStringLiteral("Не удалось прочитать изображение."));
        return false;
    }

    m_image = img;
    m_imagePath = filePath;
    m_hasValidImage = true;
    clearError();
    updatePreview();
    return true;
}

void ImageWithLinkAddDialog::updatePreview()
{
    if (!m_hasValidImage) {
        clearPreview();
        return;
    }

    const QPixmap pm = QPixmap::fromImage(m_image);
    const QPixmap scaled = pm.scaled(smallDispaly->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    smallDispaly->setPixmap(scaled);
    smallDispaly->setText(QString());
}


EditResult ImageWithLinkAddDialog::edit(QWidget* parent, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast)
{
    ImageWithLinkAddDialog dlg(parent);
    DialogUiUtils::applyFieldTitle(&dlg, fieldTitle);

    // Nullable/NULL UI
    dlg.checkBox_Nullble->setVisible(initial.itsNullable);
    dlg.checkBox_Nullble->setChecked(initial.itsNullable ? initial.itsNull : false);

    // восстановление состояния при возврате назад
    const auto initialValue = initial.effectiveValue();
    if (initialValue && initialValue->isValid() && initialValue->canConvert<QImage>()) {
        const QImage img = qvariant_cast<QImage>(*initialValue);
        if (!img.isNull()) {
            dlg.m_image = img;
            dlg.m_hasValidImage = true;
            dlg.updatePreview();
        }
    }

    struct Cache {
        QString path;
        QImage image;
        bool hasValidImage = false;
        QString imagePath;
    };
    Cache cache;
    bool hasCache = false;
    auto applyNullState = [&]() {
        const bool isNull = dlg.checkBox_Nullble->isChecked();

        // Виджеты ввода/действий, которые надо блокировать при NULL
        auto setInputsEnabled = [&](bool enabled) {
            dlg.lineEditPath->setEnabled(enabled);
            dlg.ImageAdd->setEnabled(enabled);
            dlg.ShowImage->setEnabled(enabled);
        };

        if (isNull) {
            if (!hasCache) {
                cache.path = dlg.lineEditPath->text();
                cache.image = dlg.m_image;
                cache.hasValidImage = dlg.m_hasValidImage;
                cache.imagePath = dlg.m_imagePath;
                hasCache = true;
            }

            dlg.lineEditPath->clear();

            dlg.m_image = QImage();
            dlg.m_imagePath.clear();
            dlg.m_hasValidImage = false;
            dlg.clearError();
            dlg.clearPreview();

            setInputsEnabled(false);
        } else {
            setInputsEnabled(true);
            if (hasCache) {
                dlg.lineEditPath->setText(cache.path);
                dlg.m_image = cache.image;
                dlg.m_imagePath = cache.imagePath;
                dlg.m_hasValidImage = cache.hasValidImage && !dlg.m_image.isNull();
                if (dlg.m_hasValidImage) {
                    dlg.updatePreview();
                } else {
                    dlg.clearPreview();
                }
            }
        }
    };
    QObject::connect(dlg.checkBox_Nullble, &QCheckBox::toggled, &dlg, [&]() { applyNullState(); });
    applyNullState();

    DialogUiUtils::configureNavButtons(dlg.BackBTN, dlg.NextBTN, canGoBack, isLast);

    const int result = dlg.exec();

    EditResult editResult;
    editResult.itsNullable = initial.itsNullable;
    editResult.itsNull = initial.itsNullable && dlg.checkBox_Nullble->isChecked();
    if (result == ResultPrev) {
        editResult.nav = EditNav::Prev;
    } else if (result == ResultNext) {
        editResult.nav = EditNav::Next;
        if (!editResult.itsNull) {
            if (dlg.m_hasValidImage && !dlg.m_image.isNull()) {
                editResult.setImagePayload(
                    QVariant::fromValue(dlg.m_image),
                    QVariant::fromValue(makeDemoImage(dlg.m_image))
                );
            }
        }
    } else {
        editResult.nav = EditNav::Cancel;
    }

    return editResult;
}
