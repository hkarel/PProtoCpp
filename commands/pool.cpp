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
*****************************************************************************/

#include "commands/pool.h"
#include "commands/base.h"

#include "shared/logger/logger.h"
#include "shared/logger/format.h"
#include "shared/qt/logger_operators.h"

namespace pproto::command {

bool Pool::checkUnique() const
{
    for (auto it = _map.constBegin(); it != _map.constEnd(); ++it)
        if (it.value().size() != 1)
        {
            alog::Line logLine = log_error << log_format(
                "Identifier %? was be assigned to several %?commands:",
                it.key(), (_obsoleteTrait ? "obsolete " : ""));
            for (const CommandTraits& t : it.value())
                logLine << log_format(" name=%?, multiproc=%?;",
                                      t.commandName, t.multiproc);
            return false;
        }
    return true;
}

void Pool::add(const QUuidEx* command, const char* commandName, bool multiproc)
{
    QSet<CommandTraits>& set = _map[*command];
    set.insert({commandName, multiproc});
}

QList<QUuidEx> Pool::commands() const
{
    // QList<QUuidEx> commands;
    // for (auto it = _map.constBegin(); it != _map.constEnd(); ++it)
    //     commands.append(it.key());
    // return commands;

    return _map.keys();
}

const char* Pool::commandName(const QUuidEx& command) const
{
    auto it = _map.constFind(command);
    if (it != _map.constEnd())
    {
        const QSet<CommandTraits>& set = *it;
        return (*set.constBegin()).commandName;
    }
    return "";
}

quint32 Pool::commandExists(const QUuidEx& command) const
{
    auto it = _map.constFind(command);
    if (it == _map.constEnd())
        return 0;

    const QSet<CommandTraits>& set = *it;
    return (*set.constBegin()).multiproc ? 2 : 1;
}

void Pool::setObsoleteTrait(bool)
{
    _obsoleteTrait = true;
}

Pool::Registry::Registry(const char* uuidStr, const char* commandName, bool multiproc)
    : QUuidEx(uuidStr)
{
    pool().add(this, commandName, multiproc);
}

Pool::Obsolete::Obsolete(const char* uuidStr, const char* commandName)
    : QUuidEx(uuidStr)
{
    obsoletePool().add(this, commandName, false);
}

Pool::CommandTraits::CommandTraits(const char* commandName, bool multiproc)
    : commandName(commandName), multiproc(multiproc)
{}

bool Pool::CommandTraits::operator== (const CommandTraits& ct) const
{
    return (strcmp(commandName, ct.commandName) == 0) && (multiproc == ct.multiproc);
}

Pool& pool()
{
    return safe::singleton<Pool, 0>();
}

Pool& obsoletePool()
{
    static bool first {true};
    if (first)
    {
        safe::singleton<Pool, 1>().setObsoleteTrait(true);
        first = false;
    }
    return safe::singleton<Pool, 1>();
}

bool checkUnique()
{
    if (!pool().checkUnique())
        return false;

    if (!obsoletePool().checkUnique())
        return false;

    // Требование совместимости с GCC 9.4
    QSet<QUuidEx> commands;
    for (const QUuidEx& cmd : pool().commands())
        commands.insert(cmd);

    // Требование совместимости с GCC 9.4
    QSet<QUuidEx> obsoleteCommands;
    for (const QUuidEx& cmd : obsoletePool().commands())
        obsoleteCommands.insert(cmd);

    for (const QUuidEx& command : commands)
        if (obsoleteCommands.contains(command))
        {
            log_error << log_format("Identifier %? simultaneously contained "
                                    "in two pools of commands", command);
            return false;
        }

    return true;
}

uint qHash(const Pool::CommandTraits& ct)
{
    const QByteArray& commandName =
        QByteArray::fromRawData(ct.commandName, strlen(ct.commandName));
    return qHash(commandName) + uint(ct.multiproc);
}

} // namespace pproto::command
