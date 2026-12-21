/**
 * Stone of Orthanc
 * Copyright (C) 2012-2016 Sebastien Jodogne, Medical Physics
 * Department, University Hospital of Liege, Belgium
 * Copyright (C) 2017-2023 Osimis S.A., Belgium
 * Copyright (C) 2021-2026 Sebastien Jodogne, ICTEAM UCLouvain, Belgium
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU Affero General Public License
 * as published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 **/


#include "../../../../OrthancStone/Sources/StoneException.h"
#include "../../../../OrthancStone/Sources/StoneInitialization.h"
#include "../../Common/RtViewerCore.h"
#include "../WebAssemblyStoneApplication.h"

#include <Compatibility.h>  // For std::unique_ptr<>
#include <Toolbox.h>

#include <emscripten.h>


#define DISPATCH_JAVASCRIPT_EVENT(name)                         \
  EM_ASM(                                                       \
    const customEvent = document.createEvent("CustomEvent");    \
    customEvent.initCustomEvent(name, false, false, undefined); \
    window.dispatchEvent(customEvent);                          \
    );

#define EXTERN_CATCH_EXCEPTIONS                         \
  catch (Orthanc::OrthancException& e)                  \
  {                                                     \
    LOG(ERROR) << "OrthancException: " << e.What();     \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (OrthancStone::StoneException& e)               \
  {                                                     \
    LOG(ERROR) << "StoneException: " << e.What();       \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (std::exception& e)                             \
  {                                                     \
    LOG(ERROR) << "Runtime error: " << e.what();        \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }                                                     \
  catch (...)                                           \
  {                                                     \
    LOG(ERROR) << "Native exception";                   \
    DISPATCH_JAVASCRIPT_EVENT("StoneException");        \
  }


static boost::shared_ptr<OrthancStone::WebAssemblyStoneApplication> application_;
static std::string                                                  ctSeries_;
static std::string                                                  doseInstance_;
static std::string                                                  rtStructInstance_;


extern "C"
{
  int main(int argc, char const *argv[]) 
  {
    try
    {
      OrthancStone::StoneInitialize();

      Orthanc::Logging::EnableInfoLevel(true);
      //Orthanc::Logging::EnableTraceLevel(true);
      LOG(WARNING) << "Initializing native Stone";

      LOG(WARNING) << "Compiled with Emscripten " << __EMSCRIPTEN_major__
                   << "." << __EMSCRIPTEN_minor__
                   << "." << __EMSCRIPTEN_tiny__;

      LOG(INFO) << "Endianness: " << Orthanc::EnumerationToString(Orthanc::Toolbox::DetectEndianness());

      OrthancStone::StoneApplication::Configuration configuration;
      configuration.SetLocalOrthancRoot("..");
      configuration.SetDicomCacheSize(128 * 1024 * 1024);  // 128MB

      boost::shared_ptr<OrthancStone::IApplicationCore> core(new OrthancStone::RtViewerCore);

      application_.reset(new OrthancStone::WebAssemblyStoneApplication(configuration, core));

      // Check out "index.html" for the name of the canvas
      application_->AddCanvas("RtViewer_Axial", true);
      application_->AddCanvas("RtViewer_Coronal", true);
      application_->AddCanvas("RtViewer_Sagittal", true);

      DISPATCH_JAVASCRIPT_EVENT("WasmModuleInitialized");
    }
    EXTERN_CATCH_EXCEPTIONS;

    return 0;
  }


  EMSCRIPTEN_KEEPALIVE
  void SetArgument(const char* key,
                   const char* value)
  {
    try
    {
      std::string s(key);

      // Check out "mprViewerUrl" in "../../RtViewerPlugin/OrthancExplorer.js" for the argument keys
      if (s == "ctseries")
      {
        ctSeries_ = value;
      }
      else if (s == "rtdose")
      {
        doseInstance_ = value;
      }
      else if (s == "rtstruct")
      {
        rtStructInstance_ = value;
      }
      else
      {
        LOG(WARNING) << "Ignoring unknown argument: " << s;
      }
    }
    EXTERN_CATCH_EXCEPTIONS;
  }


  EMSCRIPTEN_KEEPALIVE
  void Run()
  {
    try
    {
      if (ctSeries_.empty())
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls,
                                        "CT series was not provided using the \"?ctseries=...\" argument");
      }

      application_->Run();

      dynamic_cast<OrthancStone::RtViewerCore&>(*application_->GetCore()).
        LoadFromOrthanc(ctSeries_, doseInstance_, rtStructInstance_);
    }
    EXTERN_CATCH_EXCEPTIONS;
  }
}
