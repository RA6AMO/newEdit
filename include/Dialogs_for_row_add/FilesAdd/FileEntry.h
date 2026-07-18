#pragma once

#include <QSet>
#include <QString>
#include <QVector>

// Режим работы диалога:
// Upload — формирование набора для отправки, Download — выбор элементов для скачивания.
enum class DialogMode {
    Upload,
    Download,
    Edit
};

// Источник файла в дереве: локальная ФС или серверные метаданные.
enum class FileSource {
    Local = 0,
    Server = 1
};

// Унифицированная запись файла для обоих сценариев (upload/download).
struct FileEntry {
    QString relativePath;             // Канонический путь внутри версии (a/b/c.txt).
    QString localPath;                // Абсолютный локальный путь (актуален для upload).
    QString fileId;                   // Идентификатор файла на сервере (актуален для download).
    qint64 size = 0;                  // Размер файла в байтах.
    QString mime;                     // MIME-тип файла.
    // QString fileRole;              // file_role временно отключен.
    FileSource source = FileSource::Local;
    bool checked = true;              // Текущее состояние выбора в дереве.
    bool isReadOnly = false;          // Зафиксированный элемент: нельзя менять/удалять в UI.
    QString displayName;              // Подпись в дереве; пусто = basename(relativePath).
    bool isReplacement = false;       // Local-замена после «Редактировать» (тот же relativePath).
};

// Результат закрытия диалога: что выбрано и что явно исключено пользователем.
struct FilesDialogResult {
    bool accepted = false;                    // true только при подтверждении действия.
    QVector<FileEntry> selectedFiles;         // Только выбранные (checked) файлы.
    QSet<QString> excludedRelativePaths;      // Отмеченные как исключенные relative_path.
    QVector<QString> serverFileIdsToDelete;   // Серверные fileId, снятые в режиме Edit.
    // Каталог с копиями файлов для upload; живёт дольше диалога, чистит вызывающая сторона.
    QString uploadStagingDir;
};
