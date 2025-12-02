class apiConnection
{

public:
    apiConnection(QString serverAddress, QString serverPort);
    ~apiConnection();

    bool connectToServer(Qstring login, Qstring password);

    bool serverStatus();
    bool disconnectFromServer();
    bool isConnected() const;
    bool isDisconnected() const;

private:
    QString serverToken;
    QString serverAddress;
    QString serverPort;
    QString serverBaseUrl;

    std::unique_ptr<QNetworkAccessManager> networkManager;

    bool statusDetermination();
};
