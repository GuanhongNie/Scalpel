#include "ReagentAdmin.h"
#include "ui_ReagentAdmin.h"
#include "DBManager.h"

#define EMPTY_STRING QString("*_ _ _ _")

// 试剂类型
#define RT_PRIMARY_ANTIBODY       "一抗"
#define RT_DNA_PROBE              "DNA探针"
#define RT_RNA_PROBE              "RNA探针"
#define RT_ENZYME                 "酶"

// 染色方式
#define ST_SEQUENTIAL           "单染/顺次双染"
#define ST_PARALLEL             "并行双染"

// 清洗液
#define WS_WASHING_SOLUTION     "清洗液"
#define WS_PURE_WATER           "纯水"
#define WS_ALCOHOL              "酒精"

ReagentAdmin::ReagentAdmin(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ReagentAdmin)
{
    ui->setupUi(this);
    initializeComboBoxes();
}

ReagentAdmin::~ReagentAdmin()
{
    delete ui;
}

void ReagentAdmin::initializeComboBoxes()
{
    ui->cbbType->clear();
    ui->cbbType->addItems({RT_PRIMARY_ANTIBODY, RT_DNA_PROBE, RT_RNA_PROBE, RT_ENZYME});
    ui->cbbType->setCurrentIndex(0);

    ui->cbbStaining->clear();
    ui->cbbStaining->addItems({ST_SEQUENTIAL, ST_PARALLEL});
    connect(ui->cbbStaining, &QComboBox::currentTextChanged,
            this, [this](const QString &) {
        updateStainingTabs();
    });
    ui->cbbStaining->setCurrentIndex(0);
    updateStainingTabs();

    ui->cbbDefaultStainingProcedureSingle->clear();
    ui->cbbDefaultStainingProcedureSingle->addItem(EMPTY_STRING);

    ui->cbbDefaultHIERProcedureSingle->clear();
    ui->cbbDefaultHIERProcedureSingle->addItem(EMPTY_STRING);

    ui->cbbDefaultEnzymeProcedureSingle->clear();
    ui->cbbDefaultEnzymeProcedureSingle->addItem(EMPTY_STRING);

    ui->cbbDefaultStainingProcedureFirst->clear();
    ui->cbbDefaultStainingProcedureFirst->addItem(EMPTY_STRING);

    ui->cbbDefaultHIERProcedureFirst->clear();
    ui->cbbDefaultHIERProcedureFirst->addItem(EMPTY_STRING);    

    ui->cbbDefaultEnzymeProcedureFirst->clear();
    ui->cbbDefaultEnzymeProcedureFirst->addItem(EMPTY_STRING);

    ui->cbbDefaultStainingProcedureSecond->clear();
    ui->cbbDefaultStainingProcedureSecond->addItem(EMPTY_STRING);

    ui->cbbDefaultHIERProcedureSecond->clear();
    ui->cbbDefaultHIERProcedureSecond->addItem(EMPTY_STRING);

    ui->cbbDefaultEnzymeProcedureSecond->clear();
    ui->cbbDefaultEnzymeProcedureSecond->addItem(EMPTY_STRING);

    ui->cbbDefaultStainingProcedureDouble->clear();
    ui->cbbDefaultStainingProcedureDouble->addItem(EMPTY_STRING);

    ui->cbbDefaultHIERProcedureDouble->clear();
    ui->cbbDefaultHIERProcedureDouble->addItem(EMPTY_STRING);

    ui->cbbDefaultEnzymeProcedureDouble->clear();
    ui->cbbDefaultEnzymeProcedureDouble->addItem(EMPTY_STRING);

    // 调用DBManager::getDefaultStainingProcedureList从数据库中取出默认染色程序,把他加入到ui->cbbDefaultStainingProcedureSingle
    QStringList stainingProcedures;
    if (DBManager::instance().getDefaultStainingProcedureList(stainingProcedures))
    {
        ui->cbbDefaultStainingProcedureSingle->addItems(stainingProcedures);
        ui->cbbDefaultStainingProcedureFirst->addItems(stainingProcedures);
        ui->cbbDefaultStainingProcedureSecond->addItems(stainingProcedures);
        ui->cbbDefaultStainingProcedureDouble->addItems(stainingProcedures);
    }

    QStringList hierProcedures;
    if(DBManager::instance().getDefaultHIERProcedureList(hierProcedures))
    {
        ui->cbbDefaultHIERProcedureSingle->addItems(hierProcedures);
        ui->cbbDefaultHIERProcedureFirst->addItems(hierProcedures);
        ui->cbbDefaultHIERProcedureSecond->addItems(hierProcedures);
        ui->cbbDefaultHIERProcedureDouble->addItems(hierProcedures);
    }

    QStringList enzymeProcedures;
    if(DBManager::instance().getDefaultEnzymeProcedureList(enzymeProcedures))
    {
        ui->cbbDefaultEnzymeProcedureSingle->addItems(enzymeProcedures);
        ui->cbbDefaultEnzymeProcedureFirst->addItems(enzymeProcedures);
        ui->cbbDefaultEnzymeProcedureSecond->addItems(enzymeProcedures);
        ui->cbbDefaultEnzymeProcedureDouble->addItems(enzymeProcedures);
    }

    ui->cbbWashingSolution->clear();
    ui->cbbWashingSolution->addItems({WS_WASHING_SOLUTION, WS_PURE_WATER, WS_ALCOHOL});
    ui->cbbWashingSolution->setCurrentIndex(0);

    ui->cbbBottleSize->clear();
    ui->cbbBottleSize->addItems({"15", "30"});
    ui->cbbBottleSize->setCurrentIndex(0);
}

void ReagentAdmin::updateStainingTabs()
{
    const bool sequentialMode = ui->cbbStaining->currentText() == ST_SEQUENTIAL;

    ui->tabStaining->setTabVisible(ui->tabStaining->indexOf(ui->tabSingle), sequentialMode);
    ui->tabStaining->setTabVisible(ui->tabStaining->indexOf(ui->tabFirst), sequentialMode);
    ui->tabStaining->setTabVisible(ui->tabStaining->indexOf(ui->tabSecond), sequentialMode);
    ui->tabStaining->setTabVisible(ui->tabStaining->indexOf(ui->tabDouble), !sequentialMode);

    ui->tabStaining->setCurrentIndex(sequentialMode
        ? ui->tabStaining->indexOf(ui->tabSingle)
        : ui->tabStaining->indexOf(ui->tabDouble));
}
