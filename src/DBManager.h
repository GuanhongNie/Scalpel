#ifndef DBMANAGER_H
#define DBMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QString>
#include <QVariant>
#include <QCryptographicHash>
#include <QVector>
#include <QDate>
#include <QStringList>

class DBManager : public QObject
{
    Q_OBJECT
public:
    // 获取单例
    static DBManager &instance();

    void closeDatabase();

    // 用户管理
    struct UserInfo
    {
        QString username;
        QString passwordHash;
    };
    
    bool verifyUser(const UserInfo &userInfo);
    bool addUser(const UserInfo &userInfo);
    bool deleteUser(const QString &strUserName);
    bool editUser(const QString &strUserName, const QString &strNewPassword);
    bool getUserList();

    
    QVector<UserInfo>  m_vecUserInfo; // 用户名，密码哈希

    // 设备管理
    struct DeviceInfo
    {
        QString strDeviceName;
        QString strDeviceIP;
        QString strDevicePort;
        bool bDeviceEnabled;
    };
    bool addDevice(const DeviceInfo &deviceInfo);
    bool deleteDevice(const QString &strDeviceName);
    bool editDevice(const QString &strOldDeviceName, const QString &strNewDeviceName,
                    const QString &strNewDeviceIP, const QString &strNewDevicePort, bool enabled);
    bool getDeviceList(QVector<DeviceInfo> &devices);

    // 程序管理
    struct ProcedureInfo
    {
        int id;
        QString strName;
        QString strType;
        int iStepNumber;
        bool bFirstChoice;
    };
    bool addProcedure(const ProcedureInfo &procedureInfo);
    bool deleteProcedure(int procedureId);
    bool editProcedure(int procedureId, const QString &strNewName, const QString &strNewType, int iNewStep, bool bFirstChoise);
    bool getProcedureList(QVector<ProcedureInfo> &procedures);

    // 程序步骤管理
    struct ProcedureStepInfo
    {
        int iProcedureId;
        int iStepNumber;
        bool bRinse;
        int iPosition;
        int iAddVolume;
        QString strReagentName;
        QString strReagentType;
        double dDuration;
        int iHeatCool;
        int iTemperature;
        QString strConfig;
    };
    bool addProcedureStep(const ProcedureStepInfo &stepInfo);
    bool deleteProcedureStep(int iProcedureId, int iStepNumber);
    bool editProcedureStep(int iProcedureId, int iStepNumber, bool bRinse,   
                int iPosition, int iAddVolume, const QString &strReagentName,
                     const QString &strReagentType, double dDuration, int iHeatCool,
                     int iTemperature, const QString &strConfig);   
    bool getProcedureStepList(int iProcedureId, QVector<ProcedureStepInfo> &steps);

    bool getDefaultStainingProcedureList(QStringList &strProcedureNameList);
    bool getDefaultHIERProcedureList(QStringList &strProcedureNameList);
    bool getDefaultEnzymeProcedureList(QStringList &strProcedureNameList);
    

    // 试剂管理
    struct ReagentInfo
    {
        QString strCatalogNumber;
        QString strReagentName;
        QString strAbbreviatedName;
        QString strCommonName;
        QString strReagentType;
        QString strSupplier;
        QString strStaining; //单/双染
        QString strLotNumber;
        QDate dateManufacture;
        QDate dateExpiration;
        QString strDefaultStainingProcedureSingle;
        QString strDefaultHIERProcedureSingle;
        QString strDefaultEnzymeProcedureSingle;
        QString strDefaultStainingProcedureFirst;
        QString strDefaultHIERProcedureFirst;
        QString strDefaultEnzymeProcedureFirst;
        QString strDefaultStainingProcedureSecond;
        QString strDefaultHIERProcedureSecond;
        QString strDefaultEnzymeProcedureSecond;
        QString strDefaultStainingProcedureDouble;
        QString strDefaultHIERProcedureDouble;
        QString strDefaultEnzymeProcedureDouble;
        QString strWashingSolution;
        double dbInitialVolume;
        double dbCurrentVolume;
        double dbMinVolume;
        int iBottleSize;
        bool bToxic;
        bool bFirstChoice;
    };

    bool addReagent(const ReagentInfo &reagent);
    bool deleteReagent(const QString &strCatalogNumber);
    
    // 只可对生产日期、有效期、默认程序、洗针大用量溶液、瓶规格、有害类别、首选进行编辑修改。
    bool editReagent(const QString &strCatalogNumber, QDate &dateManufacture, QDate &dateExpiration,
                     const QString &strDefaultStainingProcedureSingle,
                     const QString &strDefaultHIERProcedureSingle,
                     const QString &strDefaultEnzymeProcedureSingle,
                     const QString &strDefaultStainingProcedureFirst,
                     const QString &strDefaultHIERProcedureFirst,
                     const QString &strDefaultEnzymeProcedureFirst,
                     const QString &strDefaultStainingProcedureSecond,
                     const QString &strDefaultHIERProcedureSecond,
                     const QString &strDefaultEnzymeProcedureSecond,
                     const QString &strDefaultStainingProcedureDouble,
                     const QString &strDefaultHIERProcedureDouble,
                     const QString &strDefaultEnzymeProcedureDouble,
                     const QString &strWashingSolution, int iBottleSize, bool bToxic, bool bFirstChoice);
                 
    // 获取设置画面的试剂列表，仅包含目录号、试剂名称、缩写、类型、供应商、首选。   
    struct SettingReagentInfo
    {
        QString strCatalogNumber;
        QString strReagentName;
        QString strAbbreviatedName;
        QString strReagentType;
        QString strSupplier;
        bool bFirstChoice;
    };              
    bool getSettingReagentList(QVector<SettingReagentInfo> &settingReagents);


private:
    explicit DBManager(QObject *parent = nullptr);
    ~DBManager();
    DBManager(const DBManager &) = delete;
    DBManager &operator=(const DBManager &) = delete;

    bool createTables();

    QSqlDatabase m_database;
    const QString m_strDBName;

    // 把明文转为 SHA256 十六进制哈希
    QString hashPassword(const QString &plainPassword);    

};

#endif // DBMANAGER_H
