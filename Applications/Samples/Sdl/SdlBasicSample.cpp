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


#include "../../../OrthancStone/Sources/Platforms/Sdl/SdlViewport.h"
#include "../../../OrthancStone/Sources/StoneException.h"
#include "../../../OrthancStone/Sources/StoneInitialization.h"

#include <SDL_timer.h>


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
    Orthanc::Logging::EnableInfoLevel(true);
    Orthanc::Logging::EnableTraceLevel(true);

    // TODO Refactoring - Move this to another sample file
    std::unique_ptr<OrthancStone::PolylineSceneLayer> layer(new OrthancStone::PolylineSceneLayer);
    layer->AddRectangle(0, 20, 200, 300, OrthancStone::Color(255,0,0));

    OrthancStone::Scene2D scene;
    scene.SetLayer(1, layer.release());

    OrthancStone::SdlOpenGLViewport v1("Hello", 640, 480);
    OrthancStone::SdlOpenGLViewport v2("World", 640, 480);

    bool stop = false;
    while (!stop)
    {
      v1.Paint(scene);
      v2.Paint(scene);

      SDL_Event event;
      while (SDL_PollEvent(&event))
      {
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_RESIZED ||
             event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
             event.window.event == SDL_WINDOWEVENT_SHOWN ||
             event.window.event == SDL_WINDOWEVENT_EXPOSED))
        {
          if (v1.GetWindowId() == event.window.windowID)
          {
            std::unique_ptr<OrthancStone::IViewport::ILock> lock(v1.Lock());
            lock->RefreshCanvasSize();
          }

          if (v2.GetWindowId() == event.window.windowID)
          {
            std::unique_ptr<OrthancStone::IViewport::ILock> lock(v2.Lock());
            lock->RefreshCanvasSize();
          }
        }
        else if (event.type == SDL_QUIT)
        {
          stop = true;
        }
        else if (event.type == SDL_TEXTINPUT)
        {
          std::string s(event.text.text);
          if (s.size() == 1)
          {
            switch (s[0])
            {
              case 'f':
                if (v1.GetWindowId() == event.text.windowID)
                {
                  v1.ToggleMaximize();
                }
                if (v2.GetWindowId() == event.text.windowID)
                {
                  v2.ToggleMaximize();
                }
                break;

              case 'q':
                stop = true;
              break;

              default:
                break;
            }
          }
        }
      }

      SDL_Delay(1);
    }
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
