#pragma once

#include <QDateTime>
#include <QDialog>
#include <QVariantMap>

#include "Dialogs_for_row_add/ValueDialogFactory.h"
#include "ui_BlueprintAdd.h"

class BlueprintAddDialog : public QDialog, private Ui::BlueprintAdd
{
    Q_OBJECT
public:
    explicit BlueprintAddDialog(QWidget *parent = nullptr);

    static EditResult edit(QWidget *parent,
                           const QString &fieldTitle,
                           const EditResult &initial,
                           bool canGoBack,
                           bool isLast);

    static EditResult editForUpdate(QWidget *parent, const QString &fieldTitle);

private slots:
    void onBackClicked();
    void onCancelClicked();
    void onNextClicked();
    void onBrowseClicked();
    void onLookClicked();
    void onBeginToggled(bool checked);
    void onEndToggled(bool checked);

private:
    void setupUiState();
    void populateStatuses();
    void applyInitial(const EditResult &initial);
    void updateLookAvailability();
    bool validateAndShowError() const;
    bool hasForbiddenSqlSequence(const QString &text) const;
    bool isPathAllowedAndExisting(const QString &path) const;
    bool isFileSizeAllowed(const QString &path) const;
    QVariantMap buildDraft() const;

private:
    QDateTime m_cachedBegin;
    QDateTime m_cachedEnd;
    bool m_hasCachedBegin = false;
    bool m_hasCachedEnd = false;

    static constexpr int ResultPrev = 5001;
    static constexpr int ResultNext = 5002;
};

