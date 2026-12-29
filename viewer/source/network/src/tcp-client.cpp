#include    <tcp-client.h>

#include    <CfgReader.h>
#include    <simspeed-command.h>

#include    <QByteArray>
#include    <QDataStream>
#include    <QIODevice>
#include    <QNetworkProxy>
#include    <QTcpSocket>
#include    <QtEndian>

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
TcpClient::TcpClient(QObject *parent) : QObject(parent)
{

}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
TcpClient::~TcpClient()
{

}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
bool TcpClient::init(const tcp_config_t &tcp_config)
{
    this->tcp_config = tcp_config;
    connectionTimer = new QTimer(this);
    connectionTimer->setInterval(tcp_config.reconnect_interval);
    connect(connectionTimer, &QTimer::timeout, this, &TcpClient::slotOnConnectionTimeout);

    socket = new QTcpSocket(this);
    in.setDevice(socket);
    in.setVersion(QDataStream::Qt_4_0);

    connect(socket, &QTcpSocket::errorOccurred, this, &TcpClient::slotAcceptError);
    connect(socket, &QTcpSocket::connected, this, &TcpClient::slotConnect);
    connect(socket, &QTcpSocket::disconnected, this, &TcpClient::slotDisconnect);
    connect(socket, &QTcpSocket::readyRead, this, &TcpClient::slotReceive);

    socket->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));

    connectionTimer->start();

    return true;
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendRequest(StructureType stype, double update_interval)
{
    if (!canSend()) return;

    network_data_t request;
    request.stype = stype;

    QDataStream stream(&request.data, QIODevice::WriteOnly);

    stream << update_interval;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendTrainProfileRequest(double update_interval, double backward_m, double forward_m, int train_id)
{
    if (!canSend()) return;

    network_data_t request;
    request.stype = STYPE_REQUEST_TRAIN_PROFILE_UPDATE;

    QDataStream stream(&request.data, QIODevice::WriteOnly);

    stream << update_interval;
    stream << backward_m;
    stream << forward_m;
    stream << train_id;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendSwitchCommand(QByteArray switch_command)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_SWITCH_CONTROL;
    request.data = switch_command;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendSignalCommand(QByteArray signal_command)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_SIGNAL_CONTROL;
    request.data = signal_command;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendBuildRouteCommand(QByteArray route_command)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_BUILD_ROUTE;
    request.data = route_command;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendTrainRouteCommand(QByteArray route_command)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_TRAIN_ROUTE;
    request.data = route_command;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendShuntingRouteCommand(QByteArray route_command)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_SHUNTING_ROUTE;
    request.data = route_command;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendControlledChange(uint16_t controlled_vehicle, uint16_t current_vehicle, uint16_t cabine_idx, bool need_debug_msg)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_CONTROLLED_CHANGE;

    QDataStream stream(&request.data, QIODevice::WriteOnly);
    stream << controlled_vehicle;
    stream << current_vehicle;
    stream << cabine_idx;
    stream << static_cast<quint8>(need_debug_msg ? 1 : 0);

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendNewTrainName(int train_idx, const QString &new_name)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_RENAME_TRAIN;

    QDataStream stream(&request.data, QIODevice::WriteOnly);

    stream << train_idx;
    stream << new_name;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendReverseTrain(int train_idx)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_REVERSE_TRAIN;

    QDataStream stream(&request.data, QIODevice::WriteOnly);

    stream << train_idx;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendSetVehicleControlPriority(int vehicle_idx, std::int8_t priority)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_SET_VEHICLE_CONTROL_PRIORITY;

    QDataStream stream(&request.data, QIODevice::WriteOnly);
    stream << vehicle_idx;
    stream << priority;

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendSimSpeedCommand(int speed_factor)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_COMMAND_SET_SIMULATION_SPEED;

    simspeed_command_t sc;
    sc.speed_factor = speed_factor;
    request.data = sc.serialize();

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::sendRequestVehicleSignals(int vehicle_idx, bool compression_allowed)
{
    if (!canSend()) return;

    network_data_t request;
    request.stype = STYPE_GET_VEHICLE_SIGNALS;

    QDataStream stream(&request.data, QIODevice::WriteOnly);
    stream << vehicle_idx;
    stream << static_cast<qint8>(compression_allowed ? 1 : 0);

    socket->write(request.serialize());
    socket->flush();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
bool TcpClient::isConnected() const
{
    if (socket == nullptr)
    {
        return false;
    }

    if (socket->state() == QAbstractSocket::ConnectedState)
    {
        return true;
    }

    return false;
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
bool TcpClient::canSend() const
{
    return socket != nullptr &&
           socket->state() == QAbstractSocket::ConnectedState;
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::connectToServer(const tcp_config_t &tcp_config)
{
    resetReceiveState();
    socket->abort();
    socket->connectToHost(QHostAddress(tcp_config.host_addr),
                          tcp_config.port,
                          QIODevice::ReadWrite);
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::process_received_data(network_data_t &net_data)
{
    switch (net_data.stype)
    {
    case STYPE_ROUTE_INFO:
        emit setRouteInfo(net_data.data);
        break;

    case STYPE_TOPOLOGY_DATA:
        emit setTopologyData(net_data.data);
        break;
/*
    case STYPE_TOPOLOGY_STATE:
        emit setTopologyState(net_data.data);
        break;
*/
    case STYPE_SWITCH_UPDATE:
        emit setSwitchState(net_data.data);
        break;

    case STYPE_TRAJ_BUSY_UPDATE:
        emit setTrajBusyState(net_data.data);
        break;

    case STYPE_SIGNALS_DATA:
        emit setSignalsData(net_data.data);
        break;

    case STYPE_STATIONS_DATA:
        emit setStationsData(net_data.data);
        break;
/*
    case STYPE_SIGNALS_STATE:
        emit setSignalsState(net_data.data);
        break;
*/
    case STYPE_SIGNAL_UPDATE:
        emit updateSignal(net_data.data);
        break;

    case STYPE_VEHICLES_INFO:
        emit setVehiclesInfo(net_data.data);
        break;
/*
    case STYPE_PLAYERS_INFO:
        emit setPlayersInfo(net_data.data);
        break;
*/
    case STYPE_PLAYERS_UPDATE:
        emit setPlayersUpdate(net_data.data);
        break;

    case STYPE_VEHICLES_POS_UPDATE:
        emit setVehiclesPositions(net_data.data);
        break;

    case STYPE_VEHICLES_STATE_UPDATE:
        emit setVehiclesData(net_data.data);
        break;

    case STYPE_VEHICLE_CONTROLLED_UPDATE:
        emit setVehicleControlled(net_data.data);
        break;

    case STYPE_TRAINS_UPDATE:
        emit setTrainInfo(net_data.data);
        break;

    case STYPE_TRAIN_PROFILE_UPDATE:
        emit setTrainProfile(net_data.data);
        break;

    case STYPE_TOPOLOGY_MODULES:
        emit setTopologyModules(net_data.data);
        break;

    case STYPE_TOPOLOGY_MODULE_UPDATE:
        emit setTopologyModuleUpdate(net_data.data);
        break;

    case STYPE_VEHICLE_CONTROL_INPUT_INIT:
        emit sigVehicleControlInputInit(net_data.data);
        break;

    case STYPE_VEHICLE_SIGNALS:
        emit sigVehicleSignalsReceived(net_data.data);
        break;

    default:

        break;
    }
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::slotConnect()
{
    resetReceiveState();
    connectionTimer->stop();
    connection_attempts = 0;
    emit connected();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::resetReceiveState()
{
    recvBuff.clear();
    received_data = network_data_t{};
    wait_data_size = 0;
    is_first_data = true;
    in.resetStatus();
}

void TcpClient::stopReconnect()
{
    reconnect_stopped = true;
    commands_enabled = false;
    connectionTimer->stop();
    resetReceiveState();
    socket->abort();
}

void TcpClient::slotDisconnect()
{
    resetReceiveState();
    if (reconnect_stopped) return;
    emit sendLogMessage("Disconnected from the server. Try to reconnect...");
    connection_attempts = 0;
    connectionTimer->start();
    emit disconnected();
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::slotOnConnectionTimeout()
{
    if (reconnect_stopped) return;
    ++connection_attempts;

    if (connection_attempts > MAX_CONNECTION_ATTEMPTS)
    {
        connectionTimer->stop();
        emit sendLogMessage("Failed to connect after " +
                            QString::number(MAX_CONNECTION_ATTEMPTS) +
                            " attempts. Giving up.");
        emit connectionAbandoned();
        return;
    }

    this->connectToServer(tcp_config);

    if (tcp_config.show_server_addr)
    {
        emit sendLogMessage("Try connect to " +
                            tcp_config.host_addr + ":" +
                            QString::number(tcp_config.port) +
                            " server... (attempt " +
                            QString::number(connection_attempts) + ")");
    }
    else
    {
        emit sendLogMessage("Try connect to server... (attempt " +
                            QString::number(connection_attempts) + ")");
    }
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::slotReceive()
{
    // Framing is reset on EVERY socket lifecycle. A frame belongs to one TCP
    // stream only. Bound all serialized/decompressed lengths before allocation.
    constexpr quint32 MaxFrame = 128u * 1024u * 1024u;
    constexpr int MinFrame = 10;
    auto badFrame = [this]() {
        emit sendLogMessage("Invalid network frame. Reconnecting...");
        resetReceiveState();
        socket->abort();
    };
    if (!canSend()) return;
    while (socket->bytesAvailable() && canSend())
    {
        recvBuff.append(socket->read(1024 * 1024));
        while (recvBuff.size() >= 4 && canSend())
        {
            const auto* bytes = reinterpret_cast<const uchar*>(recvBuff.constData());
            const quint32 size = qFromBigEndian<quint32>(bytes);
            if (size < MinFrame || size > MaxFrame) { badFrame(); return; }
            if (recvBuff.size() < size) break;
            const quint8 type = bytes[4], compressed = bytes[5];
            const unsigned header = compressed ? 14u : 10u;
            if (type > STYPE_SET_VEHICLE_CONTROL_PRIORITY || compressed > 1 || size < header)
            { badFrame(); return; }
            const quint32 payloadSize = qFromBigEndian<quint32>(bytes + header - 4);
            const bool nullPayload = payloadSize == 0xffffffffu;
            if ((nullPayload && (compressed || size != header)) ||
                (!nullPayload && payloadSize != size - header) ||
                (compressed && (qFromBigEndian<quint32>(bytes + 6) == 0 ||
                               qFromBigEndian<quint32>(bytes + 6) > MaxFrame)))
            { badFrame(); return; }
            QByteArray frame = recvBuff.left(size);
            recvBuff.remove(0,size);
            network_data_t packet;
            packet.deserialize(frame);
            if (packet.stype != static_cast<StructureType>(type))
            { badFrame(); return; }
            // Remove before callbacks: they may stop or reconnect this socket.
            process_received_data(packet);
        }
    }
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::slotAcceptError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error);
    if (socket)
    {
        emit sendLogMessage("Socket error: " + socket->errorString());
    }
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------
void TcpClient::slotSendVehicleControlCommand(const QByteArray &data)
{
    if (!commands_enabled || !canSend()) return;

    network_data_t request;
    request.stype = STYPE_SEND_VEHICLE_CONTROL_COMMAND;
    request.data = data;

    socket->write(request.serialize());
    socket->flush();
}
