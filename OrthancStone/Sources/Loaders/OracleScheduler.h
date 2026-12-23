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

#include "../OrthancStone.h"

#if !defined(ORTHANC_ENABLE_DCMTK)
#  error The macro ORTHANC_ENABLE_DCMTK must be defined
#endif

#include "../Messages/ObserverBase.h"
#include "../Oracle/GetOrthancImageCommand.h"
#include "../Oracle/GetOrthancWebViewerJpegCommand.h"
#include "../Oracle/HttpCommand.h"
#include "../Oracle/IOracle.h"
#include "../Oracle/OracleCommandExceptionMessage.h"
#include "../Oracle/OrthancRestApiCommand.h"
#include "../Oracle/ReadFileCommand.h"
#include "../StoneApplication.h"

#if ORTHANC_ENABLE_DCMTK == 1
#  include "../Oracle/ParseDicomFromFileCommand.h"
#  include "../Oracle/ParseDicomFromWadoCommand.h"
#  include "../Oracle/ParseDicomSuccessMessage.h"
#endif

namespace OrthancStone
{
  class OracleScheduler :
    public IOracleClient,
    public boost::enable_shared_from_this<OracleScheduler>,
    public New::IObservable,
    public New::TypedObservable<OracleCommandExceptionMessage>,
    public New::TypedObservable<GetOrthancImageCommand::SuccessMessage>,
    public New::TypedObservable<GetOrthancWebViewerJpegCommand::SuccessMessage>,
    public New::TypedObservable<HttpCommand::SuccessMessage>,
    public New::TypedObservable<OrthancRestApiCommand::SuccessMessage>,
#if ORTHANC_ENABLE_DCMTK == 1
    public New::TypedObservable<ParseDicomSuccessMessage>,
#endif
    public New::TypedObservable<ReadFileCommand::SuccessMessage>
  {
  public:
    static const int PRIORITY_HIGH = -1;
    static const int PRIORITY_LOW = 100;
  
  private:
    enum Priority
    {
      Priority_Low,
      Priority_Standard,
      Priority_High
    };

    class ReceiverPayload;
    class ScheduledCommand;

    typedef std::multimap<int, ScheduledCommand*>  Queue;

    StoneApplication::Context&  application_;
    Queue          standardPriorityQueue_;
    Queue          highPriorityQueue_;
    Queue          lowPriorityQueue_;
    unsigned int   maxHighPriorityCommands_;  // Used if priority <= PRIORITY_HIGH
    unsigned int   maxStandardPriorityCommands_;
    unsigned int   maxLowPriorityCommands_;  // Used if priority >= PRIORITY_LOW
    unsigned int   activeHighPriorityCommands_;
    unsigned int   activeStandardPriorityCommands_;
    unsigned int   activeLowPriorityCommands_;
    uint64_t       totalScheduled_;
    uint64_t       totalProcessed_;

    void ClearQueue(Queue& queue);

    void CheckInvariants() const;

    void ModifyNumberOfActiveCommands(Priority priority,
                                      int delta);

    void SpawnFromQueue(Queue& queue,
                        Priority priority);

    void SpawnCommands();

    void RemoveActiveCommand(const ReceiverPayload& payload);

    void ScheduleInternal(int priority,
                          ScheduledCommand* command);

    OracleScheduler(StoneApplication::Context& application,
                    unsigned int maxHighPriority,
                    unsigned int maxStandardPriority,
                    unsigned int maxLowPriority);

    template <typename Command, typename Message>
    void ScheduleInternal(const boost::shared_ptr< New::TypedObserver<Message> >& successReceiver,
                          int priority,
                          Command* command,
                          const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

  public:
    static boost::shared_ptr<OracleScheduler> Create(StoneApplication::Context& application)
    {
      return Create(application, 1, 4, 1);
    }

    static boost::shared_ptr<OracleScheduler> Create(StoneApplication::Context& application,
                                                     unsigned int maxHighPriority,
                                                     unsigned int maxStandardPriority,
                                                     unsigned int maxLowPriority);

    ~OracleScheduler();

    unsigned int GetMaxHighPriorityCommands() const
    {
      return maxHighPriorityCommands_;
    }

    unsigned int GetMaxStandardPriorityCommands() const
    {
      return maxStandardPriorityCommands_;
    }

    unsigned int GetMaxLowPriorityCommands() const
    {
      return maxLowPriorityCommands_;
    }

    uint64_t GetTotalScheduled() const
    {
      return totalScheduled_;
    }

    uint64_t GetTotalProcessed() const
    {
      return totalProcessed_;
    }

    void CancelAllRequests();

    void Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancImageCommand::SuccessMessage> >& successReceiver,
                  int priority,
                  GetOrthancImageCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

    void Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancWebViewerJpegCommand::SuccessMessage> >& successReceiver,
                  int priority,
                  GetOrthancWebViewerJpegCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

    void Schedule(const boost::shared_ptr< New::TypedObserver<HttpCommand::SuccessMessage> >& successReceiver,
                  int priority,
                  HttpCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

    void Schedule(const boost::shared_ptr< New::TypedObserver<OrthancRestApiCommand::SuccessMessage> >& successReceiver,
                  int priority,
                  OrthancRestApiCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

#if ORTHANC_ENABLE_DCMTK == 1
    void Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& successReceiver,
                  int priority,
                  ParseDicomFromFileCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);
#endif

#if ORTHANC_ENABLE_DCMTK == 1
    void Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& successReceiver,
                  int priority,
                  ParseDicomFromWadoCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);
#endif

    void Schedule(const boost::shared_ptr< New::TypedObserver<ReadFileCommand::SuccessMessage> >& successReceiver,
                  int priority,
                  ReadFileCommand* command /* Takes ownership */,
                  const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver);

    void Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancImageCommand::SuccessMessage> >& receiver,
                  int priority,
                  GetOrthancImageCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }

    void Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancWebViewerJpegCommand::SuccessMessage> >& receiver,
                  int priority,
                  GetOrthancWebViewerJpegCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }

    void Schedule(const boost::shared_ptr< New::TypedObserver<HttpCommand::SuccessMessage> >& receiver,
                  int priority,
                  HttpCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }

    void Schedule(const boost::shared_ptr< New::TypedObserver<OrthancRestApiCommand::SuccessMessage> >& receiver,
                  int priority,
                  OrthancRestApiCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }

#if ORTHANC_ENABLE_DCMTK == 1
    void Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& receiver,
                  int priority,
                  ParseDicomFromFileCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }
#endif

#if ORTHANC_ENABLE_DCMTK == 1
    void Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& receiver,
                  int priority,
                  ParseDicomFromWadoCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }
#endif

    void Schedule(const boost::shared_ptr< New::TypedObserver<ReadFileCommand::SuccessMessage> >& receiver,
                  int priority,
                  ReadFileCommand* command /* Takes ownership */)
    {
      Schedule(receiver, priority, command, boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >());
    }

    void Schedule(const boost::shared_ptr<Old::IObserver>& receiver,
                  int priority,
                  IOracleCommand* command /* Takes ownership */);

    void HandleSuccessFromOracle(const IOracleCommand& command,
                                 IMessage& result) ORTHANC_OVERRIDE;

    void HandleErrorFromOracle(const IOracleCommand& command,
                               const Orthanc::OrthancException& error) ORTHANC_OVERRIDE;
  };
}
