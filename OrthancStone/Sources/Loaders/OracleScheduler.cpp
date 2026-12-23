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


#include "OracleScheduler.h"

#include "../Oracle/ParseDicomFromFileCommand.h"
#include "../Oracle/ParseDicomFromWadoCommand.h"

namespace OrthancStone
{
  namespace
  {
    class IEmitter : public boost::noncopyable
    {
    public:
      virtual ~IEmitter()
      {
      }

      virtual bool IsReceiverAlive() const = 0;

      virtual void EmitMessage(const IMessage& message) const = 0;
    };


    template <typename MessageType>
    class NewEmitter : public IEmitter
    {
    private:
      boost::weak_ptr<OracleScheduler>                    scheduler_;
      boost::weak_ptr< New::TypedObserver<MessageType> >  receiver_;

    public:
      NewEmitter(const boost::shared_ptr<OracleScheduler>& scheduler,
                 const boost::shared_ptr< New::TypedObserver<MessageType> >& receiver) :
        scheduler_(scheduler),
        receiver_(receiver)
      {
        if (!scheduler ||
            !receiver)
        {
          throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
        }
      }

      virtual bool IsReceiverAlive() const ORTHANC_OVERRIDE
      {
        boost::shared_ptr< New::TypedObserver<MessageType> >  receiver = receiver_.lock();

        if (receiver)
        {
          return true;
        }
        else
        {
          return false;
        }
      }

      virtual void EmitMessage(const IMessage& message) const ORTHANC_OVERRIDE
      {
        boost::shared_ptr<OracleScheduler> scheduler = scheduler_.lock();
        boost::shared_ptr< New::TypedObserver<MessageType> > receiver = receiver_.lock();

        if (scheduler &&
            receiver)
        {
          /**
           * The following line is equivalent to:
           *
           *  receiver->Handle(*scheduler, dynamic_cast<const MessageType&>(message));
           *
           * However, the line above would not check whether
           * "OracleScheduler" correctly implements "TypedObservable"
           * for this message type.
           **/
          scheduler->New::TypedObservable<MessageType>::Notify(*scheduler, dynamic_cast<const MessageType&>(message));
        }
      }
    };


    class OldEmitter : public IEmitter
    {
    private:
      StoneApplication::Context&       application_;
      boost::weak_ptr<Old::IObserver>  receiver_;

    public:
      OldEmitter(StoneApplication::Context& application,
                 const boost::shared_ptr<Old::IObserver>& receiver) :
        application_(application),
        receiver_(receiver)
      {
        if (!receiver)
        {
          throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
        }
      }

      virtual bool IsReceiverAlive() const ORTHANC_OVERRIDE
      {
        boost::shared_ptr<Old::IObserver> receiver = receiver_.lock();

        if (receiver)
        {
          return true;
        }
        else
        {
          return false;
        }
      }

      virtual void EmitMessage(const IMessage& message) const ORTHANC_OVERRIDE
      {
        application_.EmitMessage(receiver_, message);
      }
    };
  }


  class OracleScheduler::ReceiverPayload : public Orthanc::IDynamicObject
  {
  private:
    Priority                                  priority_;
    std::unique_ptr<IEmitter>                 successEmitter_;
    std::unique_ptr<IEmitter>                 errorEmitter_;
    std::string                               callerName_;
    std::unique_ptr<Orthanc::IDynamicObject>  commandPayload_;

    void ExpandMessage(OracleMessage& message) const
    {
      if (message.HasCommandPayload())
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
      }

      message.SetCallerName(callerName_);

      if (commandPayload_.get() != NULL)
      {
        message.SetCommandPayload(*commandPayload_);
      }
    }

  public:
    ReceiverPayload(Priority priority,
                    IEmitter* successEmitter,
                    IEmitter* errorEmitter) :
      priority_(priority),
      successEmitter_(successEmitter),
      errorEmitter_(errorEmitter)
    {
      if (successEmitter == NULL ||
          errorEmitter == NULL)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
      }
    }

    void SetCallerName(const std::string& callerName)
    {
      callerName_ = callerName;
    }

    void AcquireCommandPayload(Orthanc::IDynamicObject* payload)
    {
      std::unique_ptr<Orthanc::IDynamicObject> protection(payload);

      if (payload == NULL)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
      }
      else if (commandPayload_.get() == NULL)
      {
        commandPayload_.reset(protection.release());
      }
      else
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
      }
    }

    Priority GetActivePriority() const
    {
      return priority_;
    }

    void EmitSuccess(StoneApplication::Context& application,
                     OracleMessage& message) const
    {
      ExpandMessage(message);

      assert(successEmitter_.get() != NULL);
      successEmitter_->EmitMessage(message);
    }

    void EmitError(StoneApplication::Context& application,
                   OracleCommandExceptionMessage& message) const
    {
      ExpandMessage(message);

      assert(errorEmitter_.get() != NULL);
      errorEmitter_->EmitMessage(message);
    }
  }; 


  class OracleScheduler::ScheduledCommand : public boost::noncopyable
  {
  private:
    std::unique_ptr<IEmitter>           successEmitter_;
    std::unique_ptr<IEmitter>           errorEmitter_;
    std::unique_ptr<OracleCommandBase>  command_;

  public:
    ScheduledCommand(IEmitter* successEmitter,
                     IEmitter* errorEmitter,
                     IOracleCommand* command) :
      successEmitter_(successEmitter),
      errorEmitter_(errorEmitter),
      command_(dynamic_cast<OracleCommandBase*>(command))
    {
      if (successEmitter == NULL ||
          errorEmitter == NULL ||
          command == NULL)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
      }
    }

    bool SubmitToOracle(StoneApplication::Context& application,
                        Priority priority,
                        const boost::shared_ptr<OracleScheduler>& scheduler)
    {
      if (successEmitter_.get() == NULL ||
          command_.get() == NULL)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
      }
      else if (successEmitter_->IsReceiverAlive() ||
               errorEmitter_->IsReceiverAlive())
      {
        /**
         * Only schedule the command for execution in the oracle, if its
         * receiver is still alive.
         **/

        std::unique_ptr<ReceiverPayload> payload(new ReceiverPayload(priority, successEmitter_.release(), errorEmitter_.release()));
        payload->SetCallerName(command_->GetCallerName());

        if (command_->HasPayload())
        {
          payload->AcquireCommandPayload(command_->ReleasePayload());
        }

        command_->AcquirePayload(payload.release());

        application.GetOracle().Submit(application.GetEnvironment(), scheduler, command_.release());
        return true;
      }
      else
      {
        return false;
      }
    }
  };


  void OracleScheduler::ClearQueue(Queue& queue)
  {
    for (Queue::iterator it = queue.begin(); it != queue.end(); ++it)
    {
      assert(it->second != NULL);
      delete it->second;

      totalProcessed_ ++;
    }

    queue.clear();
  }

  
  void OracleScheduler::CheckInvariants() const
  {
#if 0
    char buf[1024];
    sprintf(buf, "active: %d %d %d ; pending: %lu %lu %lu", 
            activeHighPriorityCommands_, activeStandardPriorityCommands_, activeLowPriorityCommands_,
            highPriorityQueue_.size(), standardPriorityQueue_.size(), lowPriorityQueue_.size());
    LOG(WARNING) << buf;
#endif
  
#ifndef NDEBUG
    assert(activeHighPriorityCommands_ <= maxHighPriorityCommands_);
    assert(activeStandardPriorityCommands_ <= maxStandardPriorityCommands_);
    assert(activeLowPriorityCommands_ <= maxLowPriorityCommands_);
    assert(totalProcessed_ <= totalScheduled_);
    
    for (Queue::const_iterator it = standardPriorityQueue_.begin(); it != standardPriorityQueue_.end(); ++it)
    {
      assert(it->first > PRIORITY_HIGH &&
             it->first < PRIORITY_LOW);
    }

    for (Queue::const_iterator it = highPriorityQueue_.begin(); it != highPriorityQueue_.end(); ++it)
    {
      assert(it->first <= PRIORITY_HIGH);
    }

    for (Queue::const_iterator it = lowPriorityQueue_.begin(); it != lowPriorityQueue_.end(); ++it)
    {
      assert(it->first >= PRIORITY_LOW);
    }
#endif
  }

  
  void OracleScheduler::ModifyNumberOfActiveCommands(Priority priority,
                                                     int delta)
  {
    switch (priority)
    {
      case Priority_High:
        assert(static_cast<int>(activeHighPriorityCommands_) + delta >= 0);
        activeHighPriorityCommands_ += delta;
        break;

      case Priority_Standard:
        assert(static_cast<int>(activeStandardPriorityCommands_) + delta >= 0);
        activeStandardPriorityCommands_ += delta;
        break;

      case Priority_Low:
        assert(static_cast<int>(activeLowPriorityCommands_) + delta >= 0);
        activeLowPriorityCommands_ += delta;
        break;

      default:
        throw Orthanc::OrthancException(Orthanc::ErrorCode_ParameterOutOfRange);
    }
  }
    

  void OracleScheduler::SpawnFromQueue(Queue& queue,
                                       Priority priority)
  {
    CheckInvariants();

    Queue::iterator item = queue.begin();
    assert(item != queue.end());

    std::unique_ptr<ScheduledCommand> command(dynamic_cast<ScheduledCommand*>(item->second));
    queue.erase(item);

    if (command.get() != NULL)
    {
      if (command->SubmitToOracle(application_, priority, shared_from_this()))
      {
        ModifyNumberOfActiveCommands(priority, 1);
      }
      else
      {
        // The receiver was destroyed, nothing was submitted to the oracle
      }
    }
    else
    {
      LOG(ERROR) << "NULL command, should never happen";
    }

    CheckInvariants();
  }

  
  void OracleScheduler::SpawnCommands()
  {
    // Send as many commands as possible to the oracle
    while (!highPriorityQueue_.empty())
    {
      if (activeHighPriorityCommands_ < maxHighPriorityCommands_)
      {
        // First fill the high-priority lane
        SpawnFromQueue(highPriorityQueue_, Priority_High);
      }
      else if (activeStandardPriorityCommands_ < maxStandardPriorityCommands_)
      {
        // There remain too many high-priority commands for the
        // high-priority lane, schedule them to the standard-priority lanes
        SpawnFromQueue(highPriorityQueue_, Priority_Standard);
      }
      else if (activeLowPriorityCommands_ < maxLowPriorityCommands_)
      {
        SpawnFromQueue(highPriorityQueue_, Priority_Low);
      }
      else
      {
        return;   // No slot available
      }
    }
  
    while (!standardPriorityQueue_.empty())
    {
      if (activeStandardPriorityCommands_ < maxStandardPriorityCommands_)
      {
        SpawnFromQueue(standardPriorityQueue_, Priority_Standard);
      }
      else if (activeLowPriorityCommands_ < maxLowPriorityCommands_)
      {
        SpawnFromQueue(standardPriorityQueue_, Priority_Low);
      }
      else
      {
        return;
      }
    }
  
    while (!lowPriorityQueue_.empty())
    {
      if (activeLowPriorityCommands_ < maxLowPriorityCommands_)
      {
        SpawnFromQueue(lowPriorityQueue_, Priority_Low);
      }
      else
      {
        return;
      }
    }  
  }
  

  void OracleScheduler::RemoveActiveCommand(const ReceiverPayload& payload)
  {
    CheckInvariants();

    totalProcessed_ ++;

    ModifyNumberOfActiveCommands(payload.GetActivePriority(), -1);
    
    SpawnCommands();

    CheckInvariants();
  }

  
  OracleScheduler::OracleScheduler(StoneApplication::Context& application,
                                   unsigned int maxHighPriority,
                                   unsigned int maxStandardPriority,
                                   unsigned int maxLowPriority) :
    application_(application),
    maxHighPriorityCommands_(maxHighPriority),
    maxStandardPriorityCommands_(maxStandardPriority),
    maxLowPriorityCommands_(maxLowPriority),
    activeHighPriorityCommands_(0),
    activeStandardPriorityCommands_(0),
    activeLowPriorityCommands_(0),
    totalScheduled_(0),
    totalProcessed_(0)
  {
    assert(PRIORITY_HIGH < 0 &&
           PRIORITY_LOW > 0);

    if (maxLowPriority == 0)
    {
      // There must be at least 1 lane available to deal with low-priority commands
      throw Orthanc::OrthancException(Orthanc::ErrorCode_ParameterOutOfRange);
    }
  }

    
  boost::shared_ptr<OracleScheduler> OracleScheduler::Create(StoneApplication::Context& application,
                                                             unsigned int maxHighPriority,
                                                             unsigned int maxStandardPriority,
                                                             unsigned int maxLowPriority)
  {
    boost::shared_ptr<OracleScheduler> scheduler
      (new OracleScheduler(application, maxHighPriority, maxStandardPriority, maxLowPriority));
    return scheduler;
  }
    

  OracleScheduler::~OracleScheduler()
  {      
    CancelAllRequests();
  }


  void OracleScheduler::CancelAllRequests()
  {      
    ClearQueue(standardPriorityQueue_);
    ClearQueue(highPriorityQueue_);
    ClearQueue(lowPriorityQueue_);
  }


  void OracleScheduler::ScheduleInternal(int priority,
                                         ScheduledCommand* command)
  {
    std::unique_ptr<ScheduledCommand> pending(command);

    if (priority <= PRIORITY_HIGH)
    {
      highPriorityQueue_.insert(std::make_pair(priority, pending.release()));
    }
    else if (priority >= PRIORITY_LOW)
    {
      lowPriorityQueue_.insert(std::make_pair(priority, pending.release()));
    }
    else
    {
      standardPriorityQueue_.insert(std::make_pair(priority, pending.release()));
    }

    totalScheduled_ ++;

    SpawnCommands();
  }


  template <typename Command, typename Message>
  void OracleScheduler::ScheduleInternal(const boost::shared_ptr< New::TypedObserver<Message> >& successReceiver,
                                         int priority,
                                         Command* command,
                                         const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    std::unique_ptr<Command> protection(command);
    std::unique_ptr<IEmitter> successEmitter(new NewEmitter<Message>(shared_from_this(), successReceiver));
    std::unique_ptr<IEmitter> errorEmitter(new NewEmitter<OracleCommandExceptionMessage>(shared_from_this(), errorReceiver));

    ScheduleInternal(priority, new ScheduledCommand(successEmitter.release(), errorEmitter.release(), protection.release()));
  }


  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancImageCommand::SuccessMessage> >& successReceiver,
                                 int priority,
                                 GetOrthancImageCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_GetOrthancImage);
    ScheduleInternal<GetOrthancImageCommand, GetOrthancImageCommand::SuccessMessage>(successReceiver, priority, command, errorReceiver);
  }


  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<GetOrthancWebViewerJpegCommand::SuccessMessage> >& successReceiver,
                                 int priority,
                                 GetOrthancWebViewerJpegCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_GetOrthancWebViewerJpeg);
    ScheduleInternal<GetOrthancWebViewerJpegCommand, GetOrthancWebViewerJpegCommand::SuccessMessage>(successReceiver, priority, command, errorReceiver);
  }


  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<HttpCommand::SuccessMessage> >& successReceiver,
                                 int priority,
                                 HttpCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_Http);
    ScheduleInternal<HttpCommand, HttpCommand::SuccessMessage>(successReceiver, priority, command, errorReceiver);
  }


  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<OrthancRestApiCommand::SuccessMessage> >& successReceiver,
                                 int priority,
                                 OrthancRestApiCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_OrthancRestApi);
    ScheduleInternal<OrthancRestApiCommand, OrthancRestApiCommand::SuccessMessage>(successReceiver, priority, command, errorReceiver);
  }


#if ORTHANC_ENABLE_DCMTK == 1
  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& successReceiver,
                                 int priority,
                                 ParseDicomFromFileCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_ParseDicomFromFile);
    ScheduleInternal<ParseDicomFromFileCommand, ParseDicomSuccessMessage>(successReceiver, priority, command, errorReceiver);
  }
#endif


#if ORTHANC_ENABLE_DCMTK == 1
  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<ParseDicomSuccessMessage> >& successReceiver,
                                 int priority,
                                 ParseDicomFromWadoCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_ParseDicomFromWado);
    ScheduleInternal<ParseDicomFromWadoCommand, ParseDicomSuccessMessage>(successReceiver, priority, command, errorReceiver);
  }
#endif


  void OracleScheduler::Schedule(const boost::shared_ptr< New::TypedObserver<ReadFileCommand::SuccessMessage> >& successReceiver,
                                 int priority,
                                 ReadFileCommand* command /* Takes ownership */,
                                 const boost::shared_ptr< New::TypedObserver<OracleCommandExceptionMessage> >& errorReceiver)
  {
    assert(command->GetType() == IOracleCommand::Type_ReadFile);
    ScheduleInternal<ReadFileCommand, ReadFileCommand::SuccessMessage>(successReceiver, priority, command, errorReceiver);
  }


  void OracleScheduler::Schedule(const boost::shared_ptr<Old::IObserver>& receiver,
                                 int priority,
                                 IOracleCommand* command /* Takes ownership */)
  {
    /**
     * Safeguard to remember that a new "Handle()" method and a call
     * to "scheduler->HandleSuccessFromOracle()" must be implemented
     * for each possible oracle command.
     **/
    assert(command->GetType() == IOracleCommand::Type_GetOrthancImage ||
           command->GetType() == IOracleCommand::Type_GetOrthancWebViewerJpeg ||
           command->GetType() == IOracleCommand::Type_Http ||
           command->GetType() == IOracleCommand::Type_OrthancRestApi ||
           command->GetType() == IOracleCommand::Type_ParseDicomFromFile ||
           command->GetType() == IOracleCommand::Type_ParseDicomFromWado ||
           command->GetType() == IOracleCommand::Type_ReadFile);

    std::unique_ptr<IEmitter> successEmitter(new OldEmitter(application_, receiver));
    std::unique_ptr<IEmitter> errorEmitter(new OldEmitter(application_, receiver));
    ScheduleInternal(priority, new ScheduledCommand(successEmitter.release(), errorEmitter.release(), command));
  }


  void OracleScheduler::HandleSuccessFromOracle(const IOracleCommand& command,
                                                IMessage& result)
  {
    OracleMessage& message = dynamic_cast<OracleMessage&>(result);

    if (!command.HasPayload())
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_InternalError);
    }
    else
    {
      const ReceiverPayload& payload = dynamic_cast<const ReceiverPayload&>(command.GetPayload());
      RemoveActiveCommand(payload);

      payload.EmitSuccess(application_, message);
    }
  }


  void OracleScheduler::HandleErrorFromOracle(const IOracleCommand& command,
                                              const Orthanc::OrthancException& error)
  {
    if (!command.HasPayload())
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_InternalError);
    }
    else
    {
      const ReceiverPayload& payload = dynamic_cast<const ReceiverPayload&>(command.GetPayload());
      RemoveActiveCommand(payload);

      OracleCommandExceptionMessage message(command.GetType(), error);
      payload.EmitError(application_, message);
    }
  }
}
