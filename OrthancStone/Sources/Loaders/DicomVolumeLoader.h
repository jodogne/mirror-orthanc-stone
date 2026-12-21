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

#include "../Volumes/DicomVolumeImage.h"
#include "SeriesFramesLoader.h"
#include "SeriesMetadataLoader.h"

namespace OrthancStone
{
  class DicomVolumeLoader : 
    public Old::ObserverBase<DicomVolumeLoader>,
    public Old::IObservable
  {
  private:
    boost::shared_ptr<SeriesFramesLoader>  framesLoader_;
    boost::shared_ptr<DicomVolumeImage>    volume_;
    bool                                   isValid_;
    bool                                   started_;
    size_t                                 remaining_;

    DicomVolumeLoader(boost::shared_ptr<SeriesFramesLoader>& framesLoader,
                      bool computeRange);

    void Handle(const FrameDecodedMessage& message);

  public:
    class VolumeReadyMessage : public IMessage
    {
      ORTHANC_STONE_MESSAGE(__FILE__, __LINE__);

      const DicomVolumeImage&  volume_;

    public:
      explicit VolumeReadyMessage(const DicomVolumeImage& volume) :
        volume_(volume)
      {
      }

      const DicomVolumeImage& GetVolume() const
      {
        return volume_;
      }
    };


    class VolumeUpdatedMessage : public IMessage
    {
      ORTHANC_STONE_MESSAGE(__FILE__, __LINE__);

    private:
      const DicomVolumeImage&  volume_;
      unsigned int             axial_;

    public:
      VolumeUpdatedMessage(const DicomVolumeImage& volume,
                           unsigned int axial) :
        volume_(volume),
        axial_(axial)
      {
      }

      const DicomVolumeImage& GetVolume() const
      {
        return volume_;
      }

      unsigned int GetAxialIndex() const
      {
        return axial_;
      }
    };


    bool IsValid() const
    {
      return isValid_;
    }

    bool IsFullyLoaded() const
    {
      return remaining_ == 0;
    }

    boost::shared_ptr<DicomVolumeImage> GetVolume() const
    {
      return volume_;
    }

    const SeriesOrderedFrames& GetOrderedFrames() const
    {
      return framesLoader_->GetOrderedFrames();
    }

    void Start(int priority,
               const DicomSource& source);
  };
}
