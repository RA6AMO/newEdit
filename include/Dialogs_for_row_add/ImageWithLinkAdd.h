#pragma once

#include <QDialog>
#include <QImage>
#include <QVariant>

#include "Dialogs_for_row_add/ui_ImageWithLink.h"
#include "Dialogs_for_row_add/ValueDialogFactory.h" // EditResult
#include "ImageView/ImgView.h"
// Максимальный допустимый размер файла изображения (10MB)
#define IMAGE_MAX_BYTES (10 * 1024 * 1024)

class ImageWithLinkAddDialog : public QDialog, private Ui::ImageWithLink
{
    Q_OBJECT
public:
    enum class ImageMode { Image, ImageWithLink };

    explicit ImageWithLinkAddDialog(QWidget* parent = nullptr, ImageMode mode = ImageMode::Image);

    static EditResult edit(QWidget* parent, ImageMode mode, const QString& fieldTitle, const EditResult& initial, bool canGoBack, bool isLast);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();
    void onImageAddClicked();
    void onShowFullImage();

private:
    void setError(const QString& message);
    void clearError();
    void clearPreview();
    bool loadAndValidateImage(const QString& filePath);
    void updatePreview();

private:
    QImage m_image;
    bool m_hasValidImage = false;
    QString m_imagePath;
    ImageMode m_mode;

    static constexpr int ResultPrev = 4001;
    static constexpr int ResultNext = 4002;
};
