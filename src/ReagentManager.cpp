#include "ReagentManager.h"
#include "ReagentAdmin.h"
#include "ui_ReagentManager.h"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QTableWidget>
#include <QTimer>
#include <QWidget>

ReagentManager::ReagentManager(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ReagentManager)
{
    ui->setupUi(this);

    ui->actionLayout->setSpacing(10);
    ui->leftActionsLayout->setSpacing(10);
    ui->rightActionsLayout->setSpacing(10);
    ui->actionLayout->addStretch(1);
    ui->btnAddReagent->setFixedWidth(76);
    ui->btnEditReagent->setFixedWidth(76);
    ui->btnDeleteReagent->setFixedWidth(76);
    ui->btnSearchNumber->setFixedWidth(76);
    ui->btnSearchName->setFixedWidth(76);
    ui->btnExport->setFixedWidth(58);
    ui->btnImport->setFixedWidth(58);
    ui->btnSendDown->setFixedWidth(58);

    ui->cbbReagentType->setFixedWidth(80);
    ui->comboBox->setFixedWidth(60);
    ui->filterLayout->insertStretch(4, 1);

    ui->tblReagent->setColumnCount(6);
    ui->tblReagent->setHorizontalHeaderLabels(
        {"目录号", "名称", "缩略名", "类型", "供应商", "首选"});
    ui->tblReagent->verticalHeader()->hide();
    ui->tblReagent->verticalHeader()->setDefaultSectionSize(28);
    ui->tblReagent->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    ui->tblReagent->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tblReagent->horizontalHeader()->setStretchLastSection(false);
    ui->tblReagent->horizontalHeader()->setStyleSheet(
        "QHeaderView::section {"
        "background-color: #C8DFF0;"
        "color: #17324D;"
        "font-weight: bold;"
        "padding: 4px;"
        "border: 1px solid #A9C3D8;"
        "}");
    ui->tblReagent->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tblReagent->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tblReagent->installEventFilter(this);
    connect(ui->btnAddReagent, &QPushButton::clicked,
            this, &ReagentManager::onAddReagent);
    connect(ui->tblReagent->model(), &QAbstractItemModel::rowsInserted,
            this, [this]() { updateTableRows(); });
    updateTableColumns();
    updateTableRows();
}

ReagentManager::~ReagentManager()
{
    delete ui;
}

void ReagentManager::onAddReagent()
{
    ReagentAdmin dialog(this);
    dialog.setWindowTitle("添加试剂");
    dialog.exec();
}

bool ReagentManager::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->tblReagent
        && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
    {
        QTimer::singleShot(0, this, [this]() {
            updateTableColumns();
            updateTableRows();
        });
    }

    return QWidget::eventFilter(watched, event);
}

void ReagentManager::updateTableColumns()
{
    const int columnWeights[] = {9, 21, 21, 21, 21, 7};
    constexpr int totalWeight = 100;
    const int availableWidth = ui->tblReagent->viewport()->width();
    int assignedWidth = 0;

    for (int column = 0; column < ui->tblReagent->columnCount(); ++column)
    {
        const int columnWidth = column == ui->tblReagent->columnCount() - 1
            ? availableWidth - assignedWidth
            : availableWidth * columnWeights[column] / totalWeight;
        ui->tblReagent->setColumnWidth(column, columnWidth);
        assignedWidth += columnWidth;
    }
}

void ReagentManager::updateTableRows()
{
    const int rowCount = ui->tblReagent->rowCount();
    for (int row = 0; row < rowCount; ++row)
    {
        if (ui->tblReagent->cellWidget(row, 5))
            continue;

        auto *cell = new QWidget(ui->tblReagent);
        auto *layout = new QHBoxLayout(cell);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setAlignment(Qt::AlignCenter);
        layout->addWidget(new QCheckBox(cell));
        ui->tblReagent->setCellWidget(row, 5, cell);
    }
}
