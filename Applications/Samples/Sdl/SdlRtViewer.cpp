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


#include "../../../OrthancStone/Sources/StoneException.h"
#include "../../../OrthancStone/Sources/StoneInitialization.h"
#include "../Common/RtViewerCore.h"
#include "SdlStoneApplication.h"

#include <boost/program_options.hpp>


namespace OrthancStone
{
  class Startup : public SdlStoneApplication::ICoreStartup
  {
  private:
    std::string  orthancUrl_;
    std::string  ctSeries_;
    std::string  doseInstance_;
    std::string  rtStructInstance_;

  public:
    Startup(int argc, char* argv[])
    {
      boost::program_options::options_description desc("Usage");

      desc.add_options()
        ("orthanc", boost::program_options::value<std::string>(),
         "Base URL of the Orthanc instance")

        ("ctseries", boost::program_options::value<std::string>(),
         "Orthanc ID of the CT series to display")

        ("rtdose", boost::program_options::value<std::string>(),
         "Orthanc ID of the RT-DOSE instance to display (optional)")

        ("rtstruct", boost::program_options::value<std::string>(),
         "Orthanc ID of the RT-STRUCT instance to display (optional)")
        ;

      std::cout << desc << std::endl;

      boost::program_options::variables_map vm;
      try
      {
        boost::program_options::store(boost::program_options::parse_command_line(argc, argv, desc), vm);
        boost::program_options::notify(vm);
      }
      catch (std::exception& e)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadParameterType,
                                        "Please check your command line options! (\"" + std::string(e.what()) + "\")");
      }

      if (vm.count("orthanc") == 0)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadParameterType,
                                        "Command-line options \"--orthanc\" is missing");
      }
      else
      {
        // maybe check URL validity here
        orthancUrl_ = vm["orthanc"].as<std::string>();
      }

      if (vm.count("ctseries") == 0)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_BadParameterType,
                                        "Command-line options \"--ctseries\" is missing");
      }
      else
      {
        ctSeries_ = vm["ctseries"].as<std::string>();
      }

      if (vm.count("rtdose") > 0)
      {
        doseInstance_ = vm["rtdose"].as<std::string>();
      }

      if (vm.count("rtstruct") > 0)
      {
        rtStructInstance_ = vm["rtstruct"].as<std::string>();
      }
    }

    const std::string& GetOrthancUrl() const
    {
      return orthancUrl_;
    }

    virtual void Start(IApplicationCore& core) ORTHANC_OVERRIDE
    {
      dynamic_cast<RtViewerCore&>(core).LoadFromOrthanc(ctSeries_, doseInstance_, rtStructInstance_);
    }
  };
}


/**
 * IMPORTANT: The full arguments to "main()" are needed for SDL on
 * Windows. Otherwise, one gets the linking error "undefined reference
 * to `SDL_main'". https://wiki.libsdl.org/FAQWindows
 **/
int main(int argc, char* argv[])
{
  int status = 0;

  OrthancStone::StoneInitialize();
  OrthancStone::SdlWindow::GlobalInitialize();

  try
  {
    std::unique_ptr<OrthancStone::Startup> startup(new OrthancStone::Startup(argc, argv));

    Orthanc::WebServiceParameters orthancWebService;
    orthancWebService.SetUrl(startup->GetOrthancUrl());

    OrthancStone::StoneApplication::Configuration configuration;
    configuration.SetRemoteOrthancParameters(orthancWebService);
    configuration.SetDicomCacheSize(128 * 1024 * 1024);  // TODO Refactoring - Remove this

    boost::shared_ptr<OrthancStone::IApplicationCore> core(new OrthancStone::RtViewerCore);

    OrthancStone::SdlStoneApplication app(configuration, core);
    app.OpenWindow("Axial", 800, 600, true /* use OpenGL */);
    app.OpenWindow("Sagittal", 800, 600, true /* use OpenGL */);
    app.OpenWindow("Coronal", 800, 600, true /* use OpenGL */);

    app.SetCoreStartup(startup.release());
    app.Run();
  }
  catch (Orthanc::OrthancException& e)
  {
    LOG(ERROR) << "OrthancException: " << e.What();
    status = -1;
  }
  catch (OrthancStone::StoneException& e)
  {
    LOG(ERROR) << "StoneException: " << e.What();
    status = -1;
  }
  catch (std::runtime_error& e)
  {
    LOG(ERROR) << "Runtime error: " << e.what();
    status = -1;
  }
  catch (...)
  {
    LOG(ERROR) << "Native exception";
    status = -1;
  }

  OrthancStone::SdlWindow::GlobalFinalize();
  OrthancStone::StoneFinalize();

  return status;
}
