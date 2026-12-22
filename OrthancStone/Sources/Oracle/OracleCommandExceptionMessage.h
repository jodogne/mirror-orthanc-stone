/**
 * Stone of Orthanc
 * Copyright (C) 2012-2016 Sebastien Jodogne, Medical Physics
 * Department, University Hospital of Liege, Belgium
 * Copyright (C) 2017-2023 Osimis S.A., Belgium
 * Copyright (C) 2021-2026 Sebastien Jodogne, ICTEAM UCLouvain, Belgium
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public License
 * as published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this program. If not, see
 * <http://www.gnu.org/licenses/>.
 **/


#pragma once

#include "IOracleCommand.h"
#include "OracleMessage.h"

#include <OrthancException.h>

namespace OrthancStone
{
  class OracleCommandExceptionMessage : public OracleMessage
  {
    ORTHANC_STONE_MESSAGE(__FILE__, __LINE__);

  private:
    IOracleCommand::Type       type_;
    Orthanc::OrthancException  exception_;

  public:
    OracleCommandExceptionMessage(const IOracleCommand& command,
                                  const Orthanc::ErrorCode& error) :
      OracleMessage(command),
      type_(command.GetType()),
      exception_(error)
    {
    }

    OracleCommandExceptionMessage(const IOracleCommand& command,
                                  const Orthanc::OrthancException& exception) :
      OracleMessage(command),
      type_(command.GetType()),
      exception_(exception)
    {
    }

    IOracleCommand::Type GetCommandType() const
    {
      return type_;
    }

    const Orthanc::OrthancException& GetException() const
    {
      return exception_;
    }
  };
}
