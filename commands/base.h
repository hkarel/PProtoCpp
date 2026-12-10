/*****************************************************************************
  The MIT License

  Copyright © 2015 Pavel Karelin (hkarel), <hkarel@yandex.ru>

  Permission is hereby granted, free of charge, to any person obtaining
  a copy of this software and associated documentation files (the
  "Software"), to deal in the Software without restriction, including
  without limitation the rights to use, copy, modify, merge, publish,
  distribute, sublicense, and/or sell copies of the Software, and to
  permit persons to whom the Software is furnished to do so, subject to
  the following conditions:

  The above copyright notice and this permission notice shall be included
  in all copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
  IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
  CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
  TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
  SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
  ---

  В модуле представлен базовый список идентификаторов команд для коммуникации
  между клиентской и серверной частями  приложения.  Так же  модуль  содержит
  структуры данных соответствующие базовым командам.
  Фактически структуры описанные в модуле являются подобием публичного  интер-
  фейса. В механизме сериализации/десериализации сообщения публичный интерфейс
  не является обязательным,  но его  наличие  позволяет  лучше  контролировать
  передаваемые данные.

  Условие надежности коммуникаций: однажды назначенный идентификатор команды
  не должен более меняться
*****************************************************************************/

#pragma once

#include "message.h"

#ifdef PPROTO_QBINARY_SERIALIZE
#include "serialize/qbinary.h"
#endif

#ifdef PPROTO_JSON_SERIALIZE
#include "serialize/json.h"
#endif

#include "shared/qt/expand_string.h"
#include <QHostAddress>

namespace pproto {

//------------------------- Список базовых команд ----------------------------

namespace command {

#if defined(__has_attribute) && __has_attribute(retain)
#define PPROTO_ATTR_USED_RETAIN __attribute__((used, retain))
#else
#define PPROTO_ATTR_USED_RETAIN __attribute__((used))
#endif

#define DECLARE_PPROTO_COMMAND(COMMAND) \
    extern const QUuidEx COMMAND; \
    namespace { \
        static const QUuidEx* const __static_dummy__##COMMAND \
        PPROTO_ATTR_USED_RETAIN = &COMMAND; \
    }

#define DECLARE_PPROTO_EVENT(EVENT) DECLARE_PPROTO_COMMAND(EVENT)

#define REGISTRY_PPROTO_COMMAND(COMMAND, STRUUID, MLTPROC) \
    const QUuidEx COMMAND = command::Pool::Registry{STRUUID, #COMMAND, MLTPROC};

#define OBSOLETE_PPROTO_COMMAND(COMMAND, STRUUID) \
    const QUuidEx __obsolete_##COMMAND = command::Pool::Obsolete{STRUUID, #COMMAND}; \
    namespace { \
        static const QUuidEx* const __static_obsolete_##COMMAND \
        PPROTO_ATTR_USED_RETAIN = &__obsolete_##COMMAND; \
    }

enum {SINGLPROC = false, MULTIPROC = true};

/**
  Информирует противоположную сторону о том, что полученная команда неизвестна
*/
DECLARE_PPROTO_COMMAND(Unknown)

/**
  Информирует противоположную сторону о том, что полученная команда устарела
*/
DECLARE_PPROTO_COMMAND(Obsolete)

/**
  Команда используется для передачи информации об ошибке
*/
DECLARE_PPROTO_COMMAND(Error)

/**
  Запрос информации о совместимости. При подключении клиент и сервер отправляют
  друг другу информацию о совместимости. Это основополагающая команда: если она
  не будет отправлена/получена, то не произойдет запуск очереди обработки сооб-
  щений для установленного соединения
*/
DECLARE_PPROTO_COMMAND(ProtocolCompatible)

/**
  Требование закрыть TCP соединение. Команда работает следующим образом: сторо-
  на, которая хочет закрыть соединение, отправляет это сообщение с информацией
  о причине закрытия соединения. Принимающая сторона записывает эту информацию
  в свой лог (или использует иным образом), затем отправляет  обратное  пустое
  сообщение. После того, как ответное сообщение получено, TCP соединение может
  быть разорвано. Такое поведение реализовано для того, чтобы сторона, с кото-
  рой разрывают соединение, имела информацию о причине разрыва
*/
DECLARE_PPROTO_COMMAND(CloseConnection)

/**
  Команда для проверки актуальности TCP соединения. Иногда возникают ситуации,
  когда TCP соединение как бы "подвисает":  данные через соединение не переда-
  ются, но разрыва TCP сессии при этом не происходит.  Такое явление можно на-
  блюдать при передаче TCP пакетов через несколько VPN туннелей.
  Команда EchoConnection позволяет  отслеживать  подобные  ситуации и принуди-
  тельно разрывать TCP соединение. После разрыва эмитируется внутреннее сооб-
  щение EchoConnection. Таким образом, приложение может корректно  обработать
  потерю соединения
*/
DECLARE_PPROTO_COMMAND(EchoConnection)

} // namespace command

//------------------------ Список базовых структур ---------------------------

namespace data {

#ifdef PPROTO_QBINARY_SERIALIZE
DEFINE_B_SERIALIZE_STREAM_OPERATORS
#endif

/**
  Структура Data используется для ассоциации целевой структуры  данных с опре-
  деленной командой. Она позволяют связать идентификатор команды со структурой
  данных, а так же задать направления передачи данных.
  В дальнейшем эти параметры будут использоваться для проверки возможности
  преобразования Message-сообщения в конкретную структуру
*/
template<
    const QUuidEx* Command,
    Message::Type MessageType1,
    Message::Type MessageType2 = Message::Type::Unknown,
    Message::Type MessageType3 = Message::Type::Unknown
>
struct Data
{
    // Идентификатор команды
    static constexpr const QUuidEx& command() {return *Command;}

    // Статус состояния данных. Выставляется в TRUE когда данные были корректно
    // прочитаны из сообщения, во всех остальных случаях флаг должен быть FALSE
    bool dataIsValid = {false};

    // Признак, что данные могут быть использованы для Message-сообщений
    // с типом Command
    static constexpr bool forCommandMessage() {
        return (MessageType1 == Message::Type::Command
                || MessageType2 == Message::Type::Command
                || MessageType3 == Message::Type::Command);
    }

    // Признак, что данные могут быть использованы для Message-сообщений
    // с типом Answer
    static constexpr bool forAnswerMessage() {
        return (MessageType1 == Message::Type::Answer
                || MessageType2 == Message::Type::Answer
                || MessageType3 == Message::Type::Answer);
    }

    // Признак, что данные могут быть использованы для Message-сообщений
    // с типом Event
    static constexpr bool forEventMessage() {
        return (MessageType1 == Message::Type::Event
                || MessageType2 == Message::Type::Event
                || MessageType3 == Message::Type::Event);
    }
};

/**
  Структура содержит информацию об ошибке произошедшей в процессе обработки
  сообщения. Структура отправляется вызывающей стороне как Answer-сообщение,
  со статусом выполнения команды (Message::execStatus) равным Error.
  См. так же описание enum Message::ExecStatus
*/
struct MessageError
{
    qint32  group = {0};  // Код группы, используется для группировки сообщений
    QUuidEx code;         // Глобальный код ошибки
    QString description;  // Описание ошибки (сериализуется в utf8)

    MessageError() = default;
    MessageError(const MessageError&) = default;

    MessageError(qint32 group, const QUuidEx& code, const QString& description);
    MessageError(qint32 group, const QUuidEx& code, const char* description);

    void assign(const MessageError& msg) {*this = msg;}

#ifdef PPROTO_QBINARY_SERIALIZE
    DECLARE_B_SERIALIZE_FUNC
#endif

#ifdef PPROTO_JSON_SERIALIZE
    J_SERIALIZE_BASE_BEGIN
        J_SERIALIZE_ITEM( group )
        J_SERIALIZE_ITEM( code  )
        J_SERIALIZE_ITEM( description )
    J_SERIALIZE_BASE_END
    J_SERIALIZE_BASE_ONE
#endif
};

/**
  Структура отправляется вызывающей стороне как Answer-сообщение, со статусом
  выполнения команды  (Message::execStatus)  равным Failed. Это означает, что
  результат выполнения команды не является успешным, но и не является ошибкой.
  Такая ситуация может возникнуть, когда  запрашиваемое  действие  невозможно
  выполнить корректно в силу разных причин, например,  неверные  логин/пароль
  при аутентификации пользователя.
  См. так же описание enum Message::ExecStatus
*/
struct MessageFailed
{
    qint32  group = {0};  // Код группы, используется для группировки сообщений
    QUuidEx code;         // Глобальный код неудачи
    QString description;  // Описание неудачи (сериализуется в utf8)

    MessageFailed() = default;
    MessageFailed(const MessageFailed&) = default;

    MessageFailed(qint32 group, const QUuidEx& code, const QString& description);
    MessageFailed(qint32 group, const QUuidEx& code, const char* description);

    void assign(const MessageFailed& msg) {*this = msg;}

#ifdef PPROTO_QBINARY_SERIALIZE
    DECLARE_B_SERIALIZE_FUNC
#endif

#ifdef PPROTO_JSON_SERIALIZE
    J_SERIALIZE_BASE_BEGIN
        J_SERIALIZE_ITEM( group )
        J_SERIALIZE_ITEM( code  )
        J_SERIALIZE_ITEM( description )
    J_SERIALIZE_BASE_END
    J_SERIALIZE_BASE_ONE
#endif
};

struct UnknownBase
{
    // Идентификатор неизвестной команды
    QUuidEx commandId;

    // Тип сокета для которого было создано сообщение
    SocketType socketType = {SocketType::Unknown};

    // Идентификатор сокета
    quint64 socketDescriptor = {quint64(-1)};

    // Наименование локального сокета (сериализуется в utf8)
    QString socketName;

    // Адрес и порт хоста для которого команда неизвестна
    QHostAddress address;
    quint16 port = {0};

#ifdef PPROTO_QBINARY_SERIALIZE
    DECLARE_B_SERIALIZE_FUNC
#endif

#ifdef PPROTO_JSON_SERIALIZE
    DECLARE_J_SERIALIZE_FUNC
#endif
};

/**
  Информационное сообщение о неизвестной команде
*/
struct Unknown : UnknownBase,  Data<&command::Unknown,
                                     Message::Type::Command>
{};

/**
  Информационное сообщение об устаревшей команде
*/
struct Obsolete : UnknownBase,  Data<&command::Obsolete,
                                      Message::Type::Command>
{};

/**
  Сообщение об ошибке возникшей на стороне сервера или клиента. Используется
  в тех случаях, когда невозможно передать информацию  об ошибке  в ответном
  сообщении при помощи MessageError
*/
struct Error : Data<&command::Error,
                     Message::Type::Command>
{
    QUuidEx commandId;   // Идентификатор команды, при выполнении которой про-
                         // изошла ошибка
    QUuidEx messageId;   // Идентификатор сообщения
    qint32  group = {0}; // Код группы, используется для группировки сообщений
    QUuidEx code;        // Глобальный код ошибки
    QString description; // Описание ошибки (сериализуется в utf8)

    void assign(const MessageError&);

#ifdef PPROTO_QBINARY_SERIALIZE
    DECLARE_B_SERIALIZE_FUNC
#endif

#ifdef PPROTO_JSON_SERIALIZE
    J_SERIALIZE_BEGIN
    #ifdef PPROTO_MESSAGE_NEW_JSON_FORMAT
        J_SERIALIZE_MAP_ITEM( "command_id", commandId )
        J_SERIALIZE_MAP_ITEM( "message_id", messageId )
    #else
        J_SERIALIZE_ITEM( commandId   )
        J_SERIALIZE_ITEM( messageId   )
    #endif
        J_SERIALIZE_ITEM( group       )
        J_SERIALIZE_ITEM( code        )
        J_SERIALIZE_ITEM( description )
    J_SERIALIZE_END
#endif
};

/**
  Структура содержит информацию о причинах закрытия TCP-соединения
*/
struct CloseConnection : Data<&command::CloseConnection,
                               Message::Type::Command>
{
//    qint32  code = {0};   // Код причины. Нулевой код соответствует
//                          // несовместимости версий протоколов.
//    QString description;  // Описание причины закрытия соединения,
//                          // (сериализуется в utf8)

    qint32  group = {0};  // Код группы, используется для группировки сообщений
    QUuidEx code;         // Глобальный код причины
    QString description;  // Описание причины закрытия соединения
                          // (сериализуется в utf8)

    CloseConnection() = default;
    CloseConnection(const CloseConnection&) = default;

    CloseConnection(const MessageError&);

#ifdef PPROTO_QBINARY_SERIALIZE
    DECLARE_B_SERIALIZE_FUNC
#endif

#ifdef PPROTO_JSON_SERIALIZE
    J_SERIALIZE_BEGIN
        J_SERIALIZE_ITEM( group )
        J_SERIALIZE_ITEM( code  )
        J_SERIALIZE_ITEM( description )
    J_SERIALIZE_END
#endif
};

//------------------------ Функции json-сериализации -------------------------

#ifdef PPROTO_JSON_SERIALIZE
template<typename This, typename Packer>
Packer& UnknownBase::jserialize(const This* ct, Packer& p)
{
    This* t = const_cast<This*>(ct);

    p.startObject();

#ifdef PPROTO_MESSAGE_NEW_JSON_FORMAT
    p.member("command_id")        & t->commandId;
    p.member("socket_type")       & t->socketType;
    p.member("socket_descriptor") & t->socketDescriptor;
    p.member("socket_name")       & t->socketName;
#else
    p.member("commandId")         & t->commandId;
    p.member("socketType")        & t->socketType;
    p.member("socketDescriptor")  & t->socketDescriptor;
    p.member("socketName")        & t->socketName;
#endif

    QString addressProtocol = "ip4";
    QString addressString;
    QString addressScopeId;

    if (p.isWriter())
    {
        addressString = t->address.toString();
        if (t->address.protocol() == QAbstractSocket::IPv6Protocol)
        {
            addressProtocol = "ip6";
            addressScopeId = t->address.scopeId();
        }
    }

#ifdef PPROTO_MESSAGE_NEW_JSON_FORMAT
    p.member("address_protocol")  & addressProtocol;
    p.member("address")           & addressString;
    p.member("address_scope_id")  & addressScopeId;
#else
    p.member("addressProtocol")   & addressProtocol;
    p.member("address")           & addressString;
    p.member("addressScopeId")    & addressScopeId;
#endif

    if (p.isReader())
    {
        t->address = QHostAddress(addressString);
        if (addressProtocol == "ip6")
            t->address.setScopeId(addressScopeId);
    }
    p.member("port") & t->port;

    return p.endObject();
}
#endif // PPROTO_JSON_SERIALIZE

} // namespace data

//----------------------- Механизм для описания ошибок -----------------------

namespace error {

/**
  Пул кодов ошибок, используется для проверки уникальности кодов ошибок
*/
QHash<QUuidEx, int>& pool();

/**
  Проверяет уникальность кодов ошибок
*/
bool checkUnique();

/**
  Trait используется в качестве маркера структуры содержащей описание ошибки
*/
struct Trait {};

#define DECL_ERROR_CODE(VAR, GROUP, CODE, DESCR) \
    struct VAR##__struct : data::MessageError, Trait { \
        VAR##__struct () : data::MessageError(GROUP, QUuidEx(CODE), DESCR) { \
            static bool b {false}; if (!b) {b = true; pool()[code]++;} \
        } \
        data::MessageFailed asFailed() const { \
            return data::MessageFailed(group, code, description); \
        } \
        template<typename... Args> \
        data::MessageError expandDescription(const Args&... args) const { \
            data::MessageError err = *this; \
            expandString(err.description, args...); \
            return err; \
        } \
    } static const VAR;

//--------------- Список глобальных ошибок для сообщения Error ---------------

/**
  Ошибка парсинга контента сообщения
*/
extern const QUuidEx MessageContentParse;

/**
  Ошибки протокола (группа 0)
*/
DECL_ERROR_CODE(protocol_incompatible, 0, "afa4209c-bd5a-4791-9713-5c3f4ab3c52b", QObject::tr("Protocol versions incompatible"))
DECL_ERROR_CODE(qbinary_parse,         0, "ed291487-d373-4aa1-93f5-c4d953e5d974", QObject::tr("QBinary parse error"))
DECL_ERROR_CODE(json_parse,            0, "db5d018b-592f-4e80-850f-ebfccfe08986", QObject::tr("Json parse error"))

} // namespace error

/**
  Вспомогателный тип для работы с ошибками
*/
struct ErrorInfo : data::MessageError
{
    typedef container_ptr<ErrorInfo> Ptr;
    static Ptr create(const data::MessageError&);
};

} // namespace pproto
