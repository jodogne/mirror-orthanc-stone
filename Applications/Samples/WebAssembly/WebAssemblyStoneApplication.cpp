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


#include "WebAssemblyStoneApplication.h"

#include "../../../OrthancStone/Sources/Platforms/WebAssembly/WebAssemblyCairoViewport.h"
#include "../../../OrthancStone/Sources/Platforms/WebAssembly/WebAssemblyViewport.h"
#include "../../../OrthancStone/Sources/Platforms/WebAssembly/WebGLViewport.h"

#include <EmbeddedResources.h>


namespace OrthancStone
{
  class WebAssemblyStoneApplication::Controller : public WebAssemblyViewport::IController
  {
  private:
    boost::shared_ptr<StoneApplication::Context>  context_;
    boost::shared_ptr<IApplicationCore>           core_;
    boost::shared_ptr<ViewportController>         controller_;

  public:
    Controller(const boost::shared_ptr<StoneApplication::Context>& context,
               const boost::shared_ptr<IApplicationCore>& core,
               const boost::shared_ptr<ViewportController>& controller) :
      context_(context),
      core_(core),
      controller_(controller)
    {
      if (!context ||
          !core ||
          !controller)
      {
        throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
      }
    }

    virtual void Paint(ICompositor& compositor) ORTHANC_OVERRIDE
    {
      compositor.Refresh(controller_->GetScene());
    }

    virtual void FitContent(unsigned int canvasWidth,
                            unsigned int canvasHeight) ORTHANC_OVERRIDE
    {
      controller_->GetScene().FitContent(canvasWidth, canvasHeight);
    }

    virtual void HandleMousePress(const PointerEvent& event) ORTHANC_OVERRIDE
    {
      controller_->HandleMousePress(event);
    }

    virtual void HandleMouseMove(const PointerEvent& event) ORTHANC_OVERRIDE
    {
      controller_->HandleMouseMove(event);
    }

    virtual void HandleMouseRelease(const PointerEvent& event) ORTHANC_OVERRIDE
    {
      controller_->HandleMouseRelease(event);
    }

    virtual void HandleMouseWheel(MouseWheelDirection direction,
                                  bool fast) ORTHANC_OVERRIDE
    {
      std::unique_ptr<IEnvironment::ILock> environmentLock(context_->GetEnvironment().AcquireLock());
      core_->HandleMouseWheel(*environmentLock, *controller_, direction, fast);
    }

    virtual void HandleKeyDown(char key) ORTHANC_OVERRIDE
    {
      std::unique_ptr<IEnvironment::ILock> environmentLock(context_->GetEnvironment().AcquireLock());
      core_->HandleKeyDown(*environmentLock, *controller_, key);
    }
  };


  WebAssemblyStoneApplication::WebAssemblyStoneApplication(const Configuration& configuration,
                                                           const boost::shared_ptr<IApplicationCore>& core) :
    StoneApplication(configuration),
    core_(core),
    started_(false)
  {
    if (!core)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_NullPointer);
    }

    Start();
  }


  void WebAssemblyStoneApplication::AddCanvas(const std::string& canvasId,
                                              bool useOpenGL)
  {
    std::unique_ptr<IViewport> viewport;

    if (useOpenGL)
    {
      viewport.reset(OrthancStone::WebGLViewport::Create(canvasId, true /* focusable */, true));
    }
    else
    {
      viewport.reset(OrthancStone::WebAssemblyCairoViewport::Create(canvasId, true /* focusable */, true));
    }

    std::string font;
    Orthanc::EmbeddedResources::GetFileResource(font, Orthanc::EmbeddedResources::UBUNTU_FONT);

    {
      std::unique_ptr<IViewport::ILock> viewportLock(viewport->Lock());
      viewportLock->GetCompositor().SetFont(0, font, 16, Orthanc::Encoding_Latin1);
    }

    boost::shared_ptr<ViewportController> controller(new ViewportController(viewport.release()));

    dynamic_cast<WebAssemblyViewport&>(controller->GetViewport()).AcquireController(
      new Controller(GetContext(), core_, controller));

    controllers_.push_back(controller);
  }


  void WebAssemblyStoneApplication::Run()
  {
    if (started_)
    {
      throw Orthanc::OrthancException(Orthanc::ErrorCode_BadSequenceOfCalls);
    }
    else
    {
      core_->CreateComponents(GetContext(), controllers_);
      started_ = true;
    }
  }
}
