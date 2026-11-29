#include "dbmanager.h"
#include <QDateTime>
#include <QSqlRecord>
#include <QDir>
#include "DebugMessage.h"
#include "GlobalDefines.h"

DBManager &DBManager::instance()
{
    static DBManager obj;
    return obj;
}

DBManager::DBManager(QObject *parent)
    : QObject(parent)
    , m_strDBName(QString("CoreDataBase.db"))
{
    if (!createTables())
    {
        DEBUG_MESSAGE("DBManager initialization failed while creating database tables");
        return;
    }

    UserInfo defaultUser;
    defaultUser.username = QString("1");
    defaultUser.passwordHash = hashPassword(QString("1"));
    if (!addUser(defaultUser))
    {
        DEBUG_MESSAGE("DBManager initialization failed while adding the default user");
        return;
    }

    if (!getUserList())
    {
        DEBUG_MESSAGE("DBManager initialization failed while loading users");
    }
}

DBManager::~DBManager()
{
    closeDatabase();
}

void DBManager::closeDatabase()
{
    if (m_database.isOpen())
    {
        m_database.close();
    }

    // 移除连接前释放成员持有的数据库句柄，避免 Qt 报告连接仍在使用。
    m_database = QSqlDatabase();
    if (QSqlDatabase::contains(m_strDBName))
    {
        QSqlDatabase::removeDatabase(m_strDBName);
    }
}


bool DBManager::createTables()
{
    if (!m_database.isValid())
    {
        m_database = QSqlDatabase::addDatabase("QSQLITE", m_strDBName );

        //在exe文件当前目录创建数据库
        QString strDBPath = QDir::currentPath() + QString("/") + m_strDBName;
        m_database.setDatabaseName(strDBPath);
    }

    // 连接可能有效但尚未打开；打开失败时后续调用仍可重试。
    if (!m_database.isOpen() && !m_database.open())
    {
        DEBUG_MESSAGE("FAILED to open core database: " << m_database.lastError().text());
        return false;
    }

    QSqlQuery createTablesQuery(m_database);

    // 创建用户表
    if (!createTablesQuery.exec(
            "CREATE TABLE IF NOT EXISTS USERS"
            "(USER_NAME TEXT NOT NULL, USER_PASSWORD TEXT NOT NULL, "
            "PRIMARY KEY(USER_NAME))"))
    {
        DEBUG_MESSAGE("FAILED to create USERS table: " << createTablesQuery.lastError().text());
        return false;
    }

    // 创建设备表
    if (!createTablesQuery.exec(
            "CREATE TABLE IF NOT EXISTS DEVICES"
            "(DEVICE_NAME TEXT NOT NULL, DEVICE_IP TEXT NOT NULL, "
            "DEVICE_PORT TEXT NOT NULL, DEVICE_ENABLED BOOLEAN DEFAULT TRUE, "
            "PRIMARY KEY(DEVICE_NAME))"))
    {
        DEBUG_MESSAGE("FAILED to create DEVICES table: " << createTablesQuery.lastError().text());
        return false;
    }

    // 创建程序表
    if (!createTablesQuery.exec(
            "CREATE TABLE IF NOT EXISTS PROCEDURE"
            "(ID INTEGER PRIMARY KEY AUTOINCREMENT, "
            "PROCEDURE_NAME TEXT NOT NULL UNIQUE, PROCEDURE_TYPE TEXT NOT NULL, "
            "STEP_NUMBER INTEGER NOT NULL, FIRST_CHOICE INTEGER NOT NULL DEFAULT 0)"))
    {
        DEBUG_MESSAGE("FAILED to create PROCEDURE table: " << createTablesQuery.lastError().text());
        return false;
    }

    // 创建程序表后创建4条默认程序
    if (!(createTablesQuery.exec(
              "INSERT OR IGNORE INTO PROCEDURE"
              "(PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE) "
              "VALUES ('*脱蜡', '" PT_PREPARATION "', 0, 1)")
          && createTablesQuery.exec(
              "INSERT OR IGNORE INTO PROCEDURE"
              "(PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE) "
              "VALUES ('*碱性修复', '" PT_HEAT_PREPROCESSING "', 0, 1)")
          && createTablesQuery.exec(
              "INSERT OR IGNORE INTO PROCEDURE"
              "(PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE) "
              "VALUES ('*酸性修复', '" PT_HEAT_PREPROCESSING "', 0, 1)")
          && createTablesQuery.exec(
              "INSERT OR IGNORE INTO PROCEDURE"
              "(PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE) "
              "VALUES ('*标准染色程序', '" PT_IHC_STAINING "', 0, 1)")))
    {
        DEBUG_MESSAGE("FAILED to insert default procedures: "
                      << createTablesQuery.lastError().text());
        return false;
    }

    // 创建程序步骤表, 存储每一个程序里面的详细步骤，通过外键关联到主表
    if( !createTablesQuery.exec(
            "CREATE TABLE IF NOT EXISTS PROCEDURE_STEP"
            "(ID INTEGER PRIMARY KEY AUTOINCREMENT, "
            "PROCEDURE_ID INTEGER NOT NULL, STEP_NO INTEGER NOT NULL, "
            "IS_RINSE BOOLEAN DEFAULT FALSE, POSITION INTEGER, "
            "ADD_VOLUME INTEGER, REAGENT_NAME TEXT, REAGENT_TYPE TEXT, "
            "DURATION REAL, HEAT_COOL INTEGER, TEMPERATURE INTEGER, CONFIG TEXT, "
            "FOREIGN KEY(PROCEDURE_ID) REFERENCES PROCEDURE(ID) ON DELETE CASCADE)"))
    {
        DEBUG_MESSAGE("FAILED to create PROCEDURE_STEP table: " << createTablesQuery.lastError().text());
        return false;
    }

    // 创建试剂表
    if( !createTablesQuery.exec(
            "CREATE TABLE IF NOT EXISTS REAGENTS"
            "(CATALOG_NUMBER TEXT PRIMARY KEY, REAGENT_NAME TEXT NOT NULL, "
            "ABBREVIATED_NAME TEXT NOT NULL, COMMON_NAME TEXT, REAGENT_TYPE TEXT NOT NULL, "
            "SUPPLIER TEXT, STAINING TEXT NOT NULL, LOT_NUMBER TEXT, "
            "DATE_MANUFACTURE DATE, DATE_EXPIRATION DATE, "
            "DEFAULT_STAINING_PROCEDURE_SINGLE TEXT, DEFAULT_HIER_PROCEDURE_SINGLE TEXT, "
            "DEFAULT_ENZYME_PROCEDURE_SINGLE TEXT, DEFAULT_STAINING_PROCEDURE_FIRST TEXT, "
            "DEFAULT_HIER_PROCEDURE_FIRST TEXT, DEFAULT_ENZYME_PROCEDURE_FIRST TEXT, "
            "DEFAULT_STAINING_PROCEDURE_SECOND TEXT, DEFAULT_HIER_PROCEDURE_SECOND TEXT, "
            "DEFAULT_ENZYME_PROCEDURE_SECOND TEXT, DEFAULT_STAINING_PROCEDURE_DOUBLE TEXT, "
            "DEFAULT_HIER_PROCEDURE_DOUBLE TEXT, DEFAULT_ENZYME_PROCEDURE_DOUBLE TEXT, "
            "WASHING_SOLUTION TEXT, INITIAL_VOLUME REAL DEFAULT 0.0, CURRENT_VOLUME REAL DEFAULT 0.0,"
            "MIN_VOLUME REAL DEFAULT 0.0,"
            "BOTTLE_SIZE INTEGER DEFAULT 0,"
            "TOXIC BOOLEAN DEFAULT FALSE,"
            "FIRST_CHOICE BOOLEAN DEFAULT FALSE)"))
    {
        DEBUG_MESSAGE("FAILED to create REAGENTS table: " << createTablesQuery.lastError().text());
        return false;
    }
    return true;
}

/***************************************************************************************************/
/*********************************** 用 户 管 理 ****************************************************/
/***************************************************************************************************/
bool DBManager::addUser(const UserInfo &userInfo)
{
    if (userInfo.username.isEmpty() || userInfo.passwordHash.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to add user: username and password must not be empty");
        return false;
    }

    QSqlQuery addUserQuery(m_database);
    // 使用占位符绑定用户数据，避免将输入拼接进 SQL。
    addUserQuery.prepare(
        "INSERT OR IGNORE INTO USERS(USER_NAME, USER_PASSWORD) "
        "VALUES (:username, :password)");
    addUserQuery.bindValue(":username", userInfo.username);
    addUserQuery.bindValue(":password", userInfo.passwordHash);
    if (!addUserQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to add user: " << userInfo.username << " - " << addUserQuery.lastError().text());
        return false;
    }

    return true;
}

bool DBManager::deleteUser(const QString &strUserName)
{
    if (strUserName.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to delete user: username must not be empty");
        return false;
    }

    QSqlQuery deleteUserQuery(m_database);
    // 使用占位符绑定用户名，避免将输入拼接进 SQL。
    deleteUserQuery.prepare("DELETE FROM USERS WHERE USER_NAME = :username");
    deleteUserQuery.bindValue(":username", strUserName);
    if (!deleteUserQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to delete user: " << strUserName << " - " << deleteUserQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::editUser(const QString &strUserName, const QString &strNewPassword)
{
    if (strUserName.isEmpty() || strNewPassword.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to edit user: username and password must not be empty");
        return false;
    }

    QSqlQuery editUserQuery(m_database);
    // 使用占位符绑定用户名和密码，避免将输入拼接进 SQL。
    editUserQuery.prepare(
        "UPDATE USERS SET USER_PASSWORD = :password WHERE USER_NAME = :username");
    editUserQuery.bindValue(":password", hashPassword(strNewPassword));
    editUserQuery.bindValue(":username", strUserName);
    if (!editUserQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to edit user: " << strUserName << " - " << editUserQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::getUserList()
{
    QSqlQuery queryUserList(m_database);
    bool bRretval = queryUserList.exec("SELECT * FROM USERS");
    if( !bRretval )
    {
        DEBUG_MESSAGE("FAILED to query user list: " << queryUserList.lastError().text());
        return bRretval;
    }

    m_vecUserInfo.clear();
    while (queryUserList.next())
    {
        QString strUserName = queryUserList.value("USER_NAME").toString();
        QString strPasswordHash = queryUserList.value("USER_PASSWORD").toString();
        struct UserInfo userInfo;
        userInfo.username = strUserName;
        userInfo.passwordHash = strPasswordHash;
        
        m_vecUserInfo.append(userInfo);
        DEBUG_MESSAGE("User: " << strUserName << ", Password Hash: " << strPasswordHash);
    }

    return true;
}

bool DBManager::verifyUser(const UserInfo &userInfo)
{
    if (userInfo.username.isEmpty() || userInfo.passwordHash.isEmpty())
    {
        return false;
    }

    for (const auto &storedUser : m_vecUserInfo)
    {
        if (storedUser.username == userInfo.username && storedUser.passwordHash == userInfo.passwordHash)
        {
            return true;
        }
    }
    return false;
}

QString DBManager::hashPassword(const QString &plainPassword)
{
    QByteArray raw = plainPassword.toUtf8();
    QByteArray hash = QCryptographicHash::hash(raw, QCryptographicHash::Sha256);
    return QString(hash.toHex());
}

/***************************************************************************************************/
/*********************************** 设 备 管 理 ****************************************************/
/***************************************************************************************************/
bool DBManager::addDevice(const DeviceInfo &deviceInfo)
{
    if (deviceInfo.strDeviceName.isEmpty() || deviceInfo.strDeviceIP.isEmpty() || deviceInfo.strDevicePort.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to add device: name, IP, and port must not be empty");
        return false;
    }

    QSqlQuery addDeviceQuery(m_database);
    // 使用占位符绑定设备信息，避免将输入拼接进 SQL。
    addDeviceQuery.prepare(
        "INSERT INTO DEVICES(DEVICE_NAME, DEVICE_IP, DEVICE_PORT, DEVICE_ENABLED) "
        "VALUES (:name, :ip, :port, :enabled)");
    addDeviceQuery.bindValue(":name", deviceInfo.strDeviceName);
    addDeviceQuery.bindValue(":ip", deviceInfo.strDeviceIP);
    addDeviceQuery.bindValue(":port", deviceInfo.strDevicePort);
    addDeviceQuery.bindValue(":enabled", deviceInfo.bDeviceEnabled);
    if (!addDeviceQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to add device: " << deviceInfo.strDeviceName << " - " << addDeviceQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::deleteDevice(const QString &strDeviceName)
{
    if (strDeviceName.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to delete device: name must not be empty");
        return false;
    }

    QSqlQuery deleteDeviceQuery(m_database);
    // 使用占位符绑定设备名，避免将输入拼接进 SQL。
    deleteDeviceQuery.prepare("DELETE FROM DEVICES WHERE DEVICE_NAME = :name");
    deleteDeviceQuery.bindValue(":name", strDeviceName);
    if (!deleteDeviceQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to delete device: " << strDeviceName << " - " << deleteDeviceQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::editDevice(const QString &strOldDeviceName, const QString &strNewDeviceName,
                           const QString &strNewDeviceIP, const QString &strNewDevicePort, bool enabled)
{
    if (strOldDeviceName.isEmpty() || strNewDeviceName.isEmpty()
        || strNewDeviceIP.isEmpty() || strNewDevicePort.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to edit device: name, IP, and port must not be empty");
        return false;
    }

    QSqlQuery editDeviceQuery(m_database);
    // 使用占位符绑定设备信息，避免将输入拼接进 SQL。
    editDeviceQuery.prepare(
        "UPDATE DEVICES SET DEVICE_NAME = :newName, DEVICE_IP = :ip, DEVICE_PORT = :port, DEVICE_ENABLED = :enabled "
        "WHERE DEVICE_NAME = :oldName");
    editDeviceQuery.bindValue(":newName", strNewDeviceName);
    editDeviceQuery.bindValue(":ip", strNewDeviceIP);
    editDeviceQuery.bindValue(":port", strNewDevicePort);
    editDeviceQuery.bindValue(":enabled", enabled);
    editDeviceQuery.bindValue(":oldName", strOldDeviceName);
    if (!editDeviceQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to edit device: " << strOldDeviceName << " - " << editDeviceQuery.lastError().text());
        return false;
    }
    if (editDeviceQuery.numRowsAffected() == 0)
    {
        DEBUG_MESSAGE("FAILED to edit device: no device found with name " << strOldDeviceName);
        return false;
    }
    return true;
}

bool DBManager::getDeviceList(QVector<DeviceInfo> &devices)
{
    QSqlQuery queryDeviceList(m_database);
    if (!queryDeviceList.exec("SELECT DEVICE_NAME, DEVICE_IP, DEVICE_PORT, DEVICE_ENABLED FROM DEVICES ORDER BY DEVICE_NAME"))
    {
        DEBUG_MESSAGE("FAILED to query device list: " << queryDeviceList.lastError().text());
        return false;
    }

    QVector<DeviceInfo> loadedDevices;
    while (queryDeviceList.next())
    {
        DeviceInfo deviceInfo;
        deviceInfo.strDeviceName = queryDeviceList.value("DEVICE_NAME").toString();
        deviceInfo.strDeviceIP = queryDeviceList.value("DEVICE_IP").toString();
        deviceInfo.strDevicePort = queryDeviceList.value("DEVICE_PORT").toString();
        deviceInfo.bDeviceEnabled = queryDeviceList.value("DEVICE_ENABLED").toBool();
        loadedDevices.append(deviceInfo);
    }

    devices = loadedDevices;
    return true;
}


/***************************************************************************************************/
/*********************************** 程 序 管 理 ****************************************************/
/***************************************************************************************************/
bool DBManager::addProcedure(const ProcedureInfo &procedureInfo)
{
    if (procedureInfo.strName.isEmpty() || procedureInfo.strType.isEmpty() || procedureInfo.iStepNumber < 0)
    {
        DEBUG_MESSAGE("FAILED to add procedure: name, type must not be empty and step count must be positive");
        return false;
    }

    QSqlQuery addProcedureQuery(m_database);
    // 使用占位符绑定程序信息，避免将输入拼接进 SQL。
    addProcedureQuery.prepare(
        "INSERT INTO PROCEDURE(PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE) "
        "VALUES (:name, :type, :stepNumber, :firstChoice)");
    addProcedureQuery.bindValue(":name", procedureInfo.strName);
    addProcedureQuery.bindValue(":type", procedureInfo.strType);
    addProcedureQuery.bindValue(":stepNumber", procedureInfo.iStepNumber);
    addProcedureQuery.bindValue(":firstChoice", procedureInfo.bFirstChoice ? 1 : 0);
    if (!addProcedureQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to add procedure: " << procedureInfo.strName << " - " << addProcedureQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::deleteProcedure(int procedureId)
{
    if (procedureId <= 0)
    {
        DEBUG_MESSAGE("FAILED to delete procedure: invalid procedure ID");
        return false;
    }

    QSqlQuery deleteProcedureQuery(m_database);
    // 使用占位符绑定程序ID，避免将输入拼接进 SQL。
    deleteProcedureQuery.prepare("DELETE FROM PROCEDURE WHERE ID = :id");
    deleteProcedureQuery.bindValue(":id", procedureId);
    if (!deleteProcedureQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to delete procedure with ID: " << procedureId << " - " << deleteProcedureQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::editProcedure(int procedureId, const QString &strNewName, const QString &strNewType, int iNewStep, bool bFirstChoise)
{
    if (procedureId <= 0 || strNewName.isEmpty() || strNewType.isEmpty() || iNewStep < 0)
    {
        DEBUG_MESSAGE("FAILED to edit procedure: invalid ID or empty name/type or non-positive step count");
        return false;
    }

    QSqlQuery editProcedureQuery(m_database);
    // 使用占位符绑定程序信息，避免将输入拼接进 SQL。
    editProcedureQuery.prepare(
        "UPDATE PROCEDURE SET PROCEDURE_NAME = :newName, PROCEDURE_TYPE = :newType, "
        "STEP_NUMBER = :newStepNumber, FIRST_CHOICE = :firstChoice "
        "WHERE ID = :id");
    editProcedureQuery.bindValue(":newName", strNewName);
    editProcedureQuery.bindValue(":newType", strNewType);
    editProcedureQuery.bindValue(":newStepNumber", iNewStep);
    editProcedureQuery.bindValue(":firstChoice", bFirstChoise ? 1 : 0);
    editProcedureQuery.bindValue(":id", procedureId);
    if (!editProcedureQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to edit procedure with ID: " << procedureId << " - " << editProcedureQuery.lastError().text());
        return false;
    }
    if (editProcedureQuery.numRowsAffected() == 0)
    {
        DEBUG_MESSAGE("FAILED to edit procedure: no procedure found with ID " << procedureId);
        return false;
    }
    return true;
}

bool DBManager::getProcedureList(QVector<ProcedureInfo> &procedures)
{
    QSqlQuery queryProcedureList(m_database);
    if (!queryProcedureList.exec("SELECT ID, PROCEDURE_NAME, PROCEDURE_TYPE, STEP_NUMBER, FIRST_CHOICE FROM PROCEDURE ORDER BY PROCEDURE_NAME"))
    {
        DEBUG_MESSAGE("FAILED to query procedure list: " << queryProcedureList.lastError().text());
        return false;
    }

    QVector<ProcedureInfo> loadedProcedures;
    while (queryProcedureList.next())
    {
        ProcedureInfo procedureInfo;
        procedureInfo.id = queryProcedureList.value("ID").toInt();
        procedureInfo.strName = queryProcedureList.value("PROCEDURE_NAME").toString();
        procedureInfo.strType = queryProcedureList.value("PROCEDURE_TYPE").toString();
        procedureInfo.iStepNumber = queryProcedureList.value("STEP_NUMBER").toInt();
        procedureInfo.bFirstChoice = queryProcedureList.value("FIRST_CHOICE").toBool();
        loadedProcedures.append(procedureInfo);
    }

    procedures = loadedProcedures;
    return true;
}


bool DBManager::getDefaultStainingProcedureList(QStringList &strProcedureNameList)
{
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT PROCEDURE_NAME FROM PROCEDURE "
        "WHERE PROCEDURE_TYPE = :procedureType ORDER BY PROCEDURE_NAME");
    query.bindValue(":procedureType", PT_IHC_STAINING);
    if (!query.exec())
    {
        DEBUG_MESSAGE("FAILED to query default staining procedures: " << query.lastError().text());
        return false;
    }

    QStringList procedureNames;
    while (query.next())
    {
        procedureNames.append(query.value("PROCEDURE_NAME").toString());
    }

    strProcedureNameList = procedureNames;
    return true;
}

bool DBManager::getDefaultHIERProcedureList(QStringList &strProcedureNameList)
{
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT PROCEDURE_NAME FROM PROCEDURE "
        "WHERE PROCEDURE_TYPE = :procedureType ORDER BY PROCEDURE_NAME");
    query.bindValue(":procedureType", PT_HEAT_PREPROCESSING);
    if (!query.exec())
    {
        DEBUG_MESSAGE("FAILED to query default HIER procedures: " << query.lastError().text());
        return false;
    }

    QStringList procedureNames;
    while (query.next())
    {
        procedureNames.append(query.value("PROCEDURE_NAME").toString());
    }

    strProcedureNameList = procedureNames;
    return true;
}

bool DBManager::getDefaultEnzymeProcedureList(QStringList &strProcedureNameList)
{
    QSqlQuery query(m_database);
    query.prepare(
        "SELECT PROCEDURE_NAME FROM PROCEDURE "
        "WHERE PROCEDURE_TYPE = :procedureType ORDER BY PROCEDURE_NAME");
    query.bindValue(":procedureType", PT_ENZYME_PREPROCESSING);
    if (!query.exec())
    {
        DEBUG_MESSAGE("FAILED to query default enzyme procedures: " << query.lastError().text());
        return false;
    }

    QStringList procedureNames;
    while (query.next())
    {
        procedureNames.append(query.value("PROCEDURE_NAME").toString());
    }

    strProcedureNameList = procedureNames;
    return true;
}

/***************************************************************************************************/
/******************************** 程 序 步 骤 管 理 *************************************************/
/***************************************************************************************************/
bool DBManager::addProcedureStep(const ProcedureStepInfo &stepInfo)
{
    if (stepInfo.iProcedureId <= 0 || stepInfo.iStepNumber <= 0)
    {
        DEBUG_MESSAGE("FAILED to add procedure step: invalid procedure ID or step number");
        return false;
    }

    QSqlQuery addProcedureStepQuery(m_database);
    // 使用占位符绑定步骤信息，避免将输入拼接进 SQL。
    addProcedureStepQuery.prepare(
        "INSERT INTO PROCEDURE_STEP(PROCEDURE_ID, STEP_NO, IS_RINSE, POSITION, ADD_VOLUME, "
        "REAGENT_NAME, REAGENT_TYPE, DURATION, HEAT_COOL, TEMPERATURE, CONFIG) "
        "VALUES (:procedureId, :stepNo, :isRinse, :position, :addVolume, "
        ":reagentName, :reagentType, :duration, :heatCool, :temperature, :config)");
    addProcedureStepQuery.bindValue(":procedureId", stepInfo.iProcedureId);
    addProcedureStepQuery.bindValue(":stepNo", stepInfo.iStepNumber);
    addProcedureStepQuery.bindValue(":isRinse", stepInfo.bRinse ? 1 : 0);
    addProcedureStepQuery.bindValue(":position", stepInfo.iPosition);
    addProcedureStepQuery.bindValue(":addVolume", stepInfo.iAddVolume);
    addProcedureStepQuery.bindValue(":reagentName", stepInfo.strReagentName);
    addProcedureStepQuery.bindValue(":reagentType", stepInfo.strReagentType);
    addProcedureStepQuery.bindValue(":duration", stepInfo.dDuration);
    addProcedureStepQuery.bindValue(":heatCool", stepInfo.iHeatCool);
    addProcedureStepQuery.bindValue(":temperature", stepInfo.iTemperature);
    addProcedureStepQuery.bindValue(":config", stepInfo.strConfig);

    if (!addProcedureStepQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to add procedure step for procedure ID: " << stepInfo.iProcedureId << " - " << addProcedureStepQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::deleteProcedureStep(int iProcedureId, int iStepNumber)
{
    if (iProcedureId <= 0 || iStepNumber <= 0)
    {
        DEBUG_MESSAGE("FAILED to delete procedure step: invalid procedure ID or step number");
        return false;
    }

    QSqlQuery deleteProcedureStepQuery(m_database);
    // 使用占位符绑定步骤信息，避免将输入拼接进 SQL。
    deleteProcedureStepQuery.prepare(
        "DELETE FROM PROCEDURE_STEP WHERE PROCEDURE_ID = :procedureId AND STEP_NO = :stepNo");
    deleteProcedureStepQuery.bindValue(":procedureId", iProcedureId);
    deleteProcedureStepQuery.bindValue(":stepNo", iStepNumber);

    if (!deleteProcedureStepQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to delete procedure step for procedure ID: " << iProcedureId << ", step number: " << iStepNumber << " - " << deleteProcedureStepQuery.lastError().text());
        return false;
    }
    return true;
}

bool DBManager::editProcedureStep(int iProcedureId, int iStepNumber, bool bRinse, int iPosition, int iAddVolume,
                                    const QString &strReagentName, const QString &strReagentType,
                                    double dDuration, int iHeatCool, int iTemperature, const QString &strConfig)
{
    if (iProcedureId <= 0 || iStepNumber <= 0)
    {
        DEBUG_MESSAGE("FAILED to edit procedure step: invalid procedure ID or step number");
        return false;
    }

    QSqlQuery editProcedureStepQuery(m_database);
    // 使用占位符绑定步骤信息，避免将输入拼接进 SQL。
    editProcedureStepQuery.prepare(
        "UPDATE PROCEDURE_STEP SET IS_RINSE = :isRinse, POSITION = :position, ADD_VOLUME = :addVolume, "
        "REAGENT_NAME = :reagentName, REAGENT_TYPE = :reagentType, DURATION = :duration, "
        "HEAT_COOL = :heatCool, TEMPERATURE = :temperature, CONFIG = :config "
        "WHERE PROCEDURE_ID = :procedureId AND STEP_NO = :stepNo");
    editProcedureStepQuery.bindValue(":isRinse", bRinse ? 1 : 0);
    editProcedureStepQuery.bindValue(":position", iPosition);
    editProcedureStepQuery.bindValue(":addVolume", iAddVolume);
    editProcedureStepQuery.bindValue(":reagentName", strReagentName);
    editProcedureStepQuery.bindValue(":reagentType", strReagentType);
    editProcedureStepQuery.bindValue(":duration", dDuration);
    editProcedureStepQuery.bindValue(":heatCool", iHeatCool);
    editProcedureStepQuery.bindValue(":temperature", iTemperature);
    editProcedureStepQuery.bindValue(":config", strConfig);
    editProcedureStepQuery.bindValue(":procedureId", iProcedureId);
    editProcedureStepQuery.bindValue(":stepNo", iStepNumber);

    if (!editProcedureStepQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to edit procedure step for procedure ID: " << iProcedureId << ", step number: " << iStepNumber << " - " << editProcedureStepQuery.lastError().text());
        return false;
    }
    if (editProcedureStepQuery.numRowsAffected() == 0)
    {
        DEBUG_MESSAGE("FAILED to edit procedure step: no matching step found");
        return false;
    }
    return true;
}

bool DBManager::getProcedureStepList(int iProcedureId, QVector<ProcedureStepInfo> &steps)
{
    if (iProcedureId <= 0)
    {
        DEBUG_MESSAGE("FAILED to get procedure steps: invalid procedure ID");
        return false;
    }

    QSqlQuery queryProcedureSteps(m_database);
    queryProcedureSteps.prepare(
        "SELECT STEP_NO, IS_RINSE, POSITION, ADD_VOLUME, REAGENT_NAME, REAGENT_TYPE, "
        "DURATION, HEAT_COOL, TEMPERATURE, CONFIG "
        "FROM PROCEDURE_STEP WHERE PROCEDURE_ID = :procedureId ORDER BY STEP_NO");
    queryProcedureSteps.bindValue(":procedureId", iProcedureId);

    if (!queryProcedureSteps.exec())
    {
        DEBUG_MESSAGE("FAILED to query procedure steps for procedure ID: " << iProcedureId << " - " << queryProcedureSteps.lastError().text());
        return false;
    }

    QVector<ProcedureStepInfo> loadedSteps;
    while (queryProcedureSteps.next())
    {
        ProcedureStepInfo stepInfo;
        stepInfo.iStepNumber = queryProcedureSteps.value("STEP_NO").toInt();
        stepInfo.bRinse = queryProcedureSteps.value("IS_RINSE").toBool();
        stepInfo.iPosition = queryProcedureSteps.value("POSITION").toInt();
        stepInfo.iAddVolume = queryProcedureSteps.value("ADD_VOLUME").toInt();
        stepInfo.strReagentName = queryProcedureSteps.value("REAGENT_NAME").toString();
        stepInfo.strReagentType = queryProcedureSteps.value("REAGENT_TYPE").toString();
        stepInfo.dDuration = queryProcedureSteps.value("DURATION").toDouble();
        stepInfo.iHeatCool = queryProcedureSteps.value("HEAT_COOL").toInt();
        stepInfo.iTemperature = queryProcedureSteps.value("TEMPERATURE").toInt();
        stepInfo.strConfig = queryProcedureSteps.value("CONFIG").toString();

        loadedSteps.append(stepInfo);
    }

    steps = loadedSteps;
    return true;
}
    

/***************************************************************************************************/
/*********************************** 试 剂 管 理 ***************************************************/
/***************************************************************************************************/

bool DBManager::addReagent(const ReagentInfo &reagent)
{
    // 目录号,试剂名称, 缩写名称, 类型， 染色不能为空
    if(reagent.strCatalogNumber.isEmpty() || reagent.strReagentName.isEmpty() ||
       reagent.strAbbreviatedName.isEmpty() || reagent.strReagentType.isEmpty() || reagent.strStaining.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to add reagent: catalog number, name, abbreviated name, type, and staining must not be empty");
        return false;
    }

    QSqlQuery addReagentQuery(m_database);
    // 使用占位符绑定设备信息，避免将输入拼接进 SQL。
    addReagentQuery.prepare(
        "INSERT INTO REAGENTS(CATALOG_NUMBER, REAGENT_NAME, ABBREVIATED_NAME, COMMON_NAME, REAGENT_TYPE, "
        "SUPPLIER, STAINING, LOT_NUMBER, DATE_MANUFACTURE, DATE_EXPIRATION, "
        "DEFAULT_STAINING_PROCEDURE_SINGLE, DEFAULT_HIER_PROCEDURE_SINGLE, DEFAULT_ENZYME_PROCEDURE_SINGLE, "
        "DEFAULT_STAINING_PROCEDURE_FIRST, DEFAULT_HIER_PROCEDURE_FIRST, DEFAULT_ENZYME_PROCEDURE_FIRST, "
        "DEFAULT_STAINING_PROCEDURE_SECOND, DEFAULT_HIER_PROCEDURE_SECOND, DEFAULT_ENZYME_PROCEDURE_SECOND, "
        "DEFAULT_STAINING_PROCEDURE_DOUBLE, DEFAULT_HIER_PROCEDURE_DOUBLE, DEFAULT_ENZYME_PROCEDURE_DOUBLE, "
        "WASHING_SOLUTION, INITIAL_VOLUME, CURRENT_VOLUME, MIN_VOLUME,"
        "BOTTLE_SIZE,"
        "TOXIC,"
        "FIRST_CHOICE) "
        "VALUES (:catalogNumber, :reagentName, :abbreviatedName, :commonName, :reagentType,"
        ":supplier,:staining,:lotNumber,:dateManufacture,:dateExpiration,"
        ":defaultStainingProcedureSingle,:defaultHIERProcedureSingle,:defaultEnzymeProcedureSingle,"
        ":defaultStainingProcedureFirst,:defaultHIERProcedureFirst,:defaultEnzymeProcedureFirst,"
        ":defaultStainingProcedureSecond,:defaultHIERProcedureSecond,:defaultEnzymeProcedureSecond,"
        ":defaultStainingProcedureDouble,:defaultHIERProcedureDouble,:defaultEnzymeProcedureDouble,"
        ":washingSolution,:initialVolume,:currentVolume,:minVolume,"
        ":bottleSize,"
        ":toxic,"
        ":firstChoice)");
        addReagentQuery.bindValue(":catalogNumber", reagent.strCatalogNumber);
        addReagentQuery.bindValue(":reagentName", reagent.strReagentName);
        addReagentQuery.bindValue(":abbreviatedName", reagent.strAbbreviatedName);
        addReagentQuery.bindValue(":commonName", reagent.strCommonName);
        addReagentQuery.bindValue(":reagentType", reagent.strReagentType);
        addReagentQuery.bindValue(":supplier", reagent.strSupplier);
        addReagentQuery.bindValue(":staining", reagent.strStaining);
        addReagentQuery.bindValue(":lotNumber", reagent.strLotNumber);
        addReagentQuery.bindValue(":dateManufacture", reagent.dateManufacture);
        addReagentQuery.bindValue(":dateExpiration", reagent.dateExpiration);
        addReagentQuery.bindValue(":defaultStainingProcedureSingle", reagent.strDefaultStainingProcedureSingle);
        addReagentQuery.bindValue(":defaultHIERProcedureSingle", reagent.strDefaultHIERProcedureSingle);
        addReagentQuery.bindValue(":defaultEnzymeProcedureSingle", reagent.strDefaultEnzymeProcedureSingle);
        addReagentQuery.bindValue(":defaultStainingProcedureFirst", reagent.strDefaultStainingProcedureFirst);
        addReagentQuery.bindValue(":defaultHIERProcedureFirst", reagent.strDefaultHIERProcedureFirst);
        addReagentQuery.bindValue(":defaultEnzymeProcedureFirst", reagent.strDefaultEnzymeProcedureFirst);
        addReagentQuery.bindValue(":defaultStainingProcedureSecond", reagent.strDefaultStainingProcedureSecond);
        addReagentQuery.bindValue(":defaultHIERProcedureSecond", reagent.strDefaultHIERProcedureSecond);
        addReagentQuery.bindValue(":defaultEnzymeProcedureSecond", reagent.strDefaultEnzymeProcedureSecond);
        addReagentQuery.bindValue(":defaultStainingProcedureDouble", reagent.strDefaultStainingProcedureDouble);
        addReagentQuery.bindValue(":defaultHIERProcedureDouble", reagent.strDefaultHIERProcedureDouble);
        addReagentQuery.bindValue(":defaultEnzymeProcedureDouble", reagent.strDefaultEnzymeProcedureDouble);
        addReagentQuery.bindValue(":washingSolution", reagent.strWashingSolution);
        addReagentQuery.bindValue(":initialVolume", reagent.dbInitialVolume);
        addReagentQuery.bindValue(":currentVolume", reagent.dbCurrentVolume);
        addReagentQuery.bindValue(":minVolume", reagent.dbMinVolume);
        addReagentQuery.bindValue(":bottleSize", reagent.iBottleSize);
        addReagentQuery.bindValue(":toxic", reagent.bToxic);
        addReagentQuery.bindValue(":firstChoice", reagent.bFirstChoice);

    if (!addReagentQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to add reagent: " << reagent.strCatalogNumber << " - " << addReagentQuery.lastError().text());
        return false;
    }

    return true;
}

 bool DBManager::deleteReagent(const QString &strCatalogNumber)
{
    if (strCatalogNumber.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to delete reagent: catalog number must not be empty");
        return false;
    }

    QSqlQuery deleteReagentQuery(m_database);
    // 使用占位符绑定目录号，避免将输入拼接进 SQL。
    deleteReagentQuery.prepare("DELETE FROM REAGENTS WHERE CATALOG_NUMBER = :catalogNumber");
    deleteReagentQuery.bindValue(":catalogNumber", strCatalogNumber);
    if (!deleteReagentQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to delete reagent: " << strCatalogNumber << " - " << deleteReagentQuery.lastError().text());
        return false;
    }
    return true;
}

// 只可对生产日期、有效期、默认程序、洗针大用量溶液、瓶规格、有害类别、首选进行编辑修改。
bool DBManager::editReagent(const QString &strCatalogNumber, QDate &dateManufacture, QDate &dateExpiration,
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
                    const QString &strWashingSolution, int iBottleSize, bool bToxic, bool bFirstChoice)
{
    if( strCatalogNumber.isEmpty())
    {
        DEBUG_MESSAGE("FAILED to edit reagent: catalog number must not be empty");
        return false;
    }

    QSqlQuery editReagentQuery(m_database);
    // 使用占位符绑定目录号和其他信息，避免将输入拼接进 SQL。
    editReagentQuery.prepare(
        "UPDATE REAGENTS SET DATE_MANUFACTURE = :dateManufacture, DATE_EXPIRATION = :dateExpiration, "
        "DEFAULT_STAINING_PROCEDURE_SINGLE = :defaultStainingProcedureSingle, "
        "DEFAULT_HIER_PROCEDURE_SINGLE = :defaultHIERProcedureSingle, "
        "DEFAULT_ENZYME_PROCEDURE_SINGLE = :defaultEnzymeProcedureSingle, "
        "DEFAULT_STAINING_PROCEDURE_FIRST = :defaultStainingProcedureFirst, "
        "DEFAULT_HIER_PROCEDURE_FIRST = :defaultHIERProcedureFirst, "
        "DEFAULT_ENZYME_PROCEDURE_FIRST = :defaultEnzymeProcedureFirst, "
        "DEFAULT_STAINING_PROCEDURE_SECOND = :defaultStainingProcedureSecond, "
        "DEFAULT_HIER_PROCEDURE_SECOND = :defaultHIERProcedureSecond, "
        "DEFAULT_ENZYME_PROCEDURE_SECOND = :defaultEnzymeProcedureSecond, "
        "DEFAULT_STAINING_PROCEDURE_DOUBLE = :defaultStainingProcedureDouble, "
        "DEFAULT_HIER_PROCEDURE_DOUBLE = :defaultHIERProcedureDouble, "
        "DEFAULT_ENZYME_PROCEDURE_DOUBLE = :defaultEnzymeProcedureDouble, "
        "WASHING_SOLUTION = :washingSolution, BOTTLE_SIZE = :bottleSize, TOXIC = :toxic, FIRST_CHOICE = :firstChoice "
        "WHERE CATALOG_NUMBER = :catalogNumber");

    editReagentQuery.bindValue(":dateManufacture", dateManufacture);
    editReagentQuery.bindValue(":dateExpiration", dateExpiration);
    editReagentQuery.bindValue(":defaultStainingProcedureSingle", strDefaultStainingProcedureSingle);
    editReagentQuery.bindValue(":defaultHIERProcedureSingle", strDefaultHIERProcedureSingle);
    editReagentQuery.bindValue(":defaultEnzymeProcedureSingle", strDefaultEnzymeProcedureSingle);
    editReagentQuery.bindValue(":defaultStainingProcedureFirst", strDefaultStainingProcedureFirst);
    editReagentQuery.bindValue(":defaultHIERProcedureFirst", strDefaultHIERProcedureFirst);
    editReagentQuery.bindValue(":defaultEnzymeProcedureFirst", strDefaultEnzymeProcedureFirst);
    editReagentQuery.bindValue(":defaultStainingProcedureSecond", strDefaultStainingProcedureSecond);
    editReagentQuery.bindValue(":defaultHIERProcedureSecond", strDefaultHIERProcedureSecond);
    editReagentQuery.bindValue(":defaultEnzymeProcedureSecond", strDefaultEnzymeProcedureSecond);
    editReagentQuery.bindValue(":defaultStainingProcedureDouble", strDefaultStainingProcedureDouble);
    editReagentQuery.bindValue(":defaultHIERProcedureDouble", strDefaultHIERProcedureDouble);
    editReagentQuery.bindValue(":defaultEnzymeProcedureDouble", strDefaultEnzymeProcedureDouble);
    editReagentQuery.bindValue(":washingSolution", strWashingSolution);
    editReagentQuery.bindValue(":bottleSize", iBottleSize);
    editReagentQuery.bindValue(":toxic", bToxic);
    editReagentQuery.bindValue(":firstChoice", bFirstChoice);
    editReagentQuery.bindValue(":catalogNumber", strCatalogNumber);

    if (!editReagentQuery.exec())
    {
        DEBUG_MESSAGE("FAILED to edit reagent: " << strCatalogNumber << " - " << editReagentQuery.lastError().text());
        return false;
    }
    return true;
}

// 获取设置画面的试剂列表，仅包含目录号、试剂名称、缩写、类型、供应商、首选。 
bool DBManager::getSettingReagentList(QVector<SettingReagentInfo> &settingReagents)
{
    QSqlQuery queryReagentList(m_database);
    if (!queryReagentList.exec("SELECT CATALOG_NUMBER, REAGENT_NAME, ABBREVIATED_NAME, REAGENT_TYPE, SUPPLIER, FIRST_CHOICE FROM REAGENTS ORDER BY REAGENT_NAME"))
    {
        DEBUG_MESSAGE("FAILED to query setting reagent list: " << queryReagentList.lastError().text());
        return false;
    }

    QVector<SettingReagentInfo> loadedReagents;
    while (queryReagentList.next())
    {
        SettingReagentInfo reagentInfo;
        reagentInfo.strCatalogNumber = queryReagentList.value("CATALOG_NUMBER").toString();
        reagentInfo.strReagentName = queryReagentList.value("REAGENT_NAME").toString();
        reagentInfo.strAbbreviatedName = queryReagentList.value("ABBREVIATED_NAME").toString();
        reagentInfo.strReagentType = queryReagentList.value("REAGENT_TYPE").toString();
        reagentInfo.strSupplier = queryReagentList.value("SUPPLIER").toString();
        reagentInfo.bFirstChoice = queryReagentList.value("FIRST_CHOICE").toBool();
        loadedReagents.append(reagentInfo);
    }

    settingReagents = loadedReagents;
    return true;
}