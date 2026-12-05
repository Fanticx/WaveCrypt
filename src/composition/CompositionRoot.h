#pragma once

#include <memory>
#include <vector>

#include "application/usecases/AnalyzeSpectrum.h"
#include "application/usecases/HideMessage.h"
#include "application/usecases/LoadTrack.h"
#include "application/usecases/RevealMessage.h"
#include "infrastructure/audio/WaveOutPlayer.h"
#include "infrastructure/codecs/MediaFoundationDecoder.h"
#include "infrastructure/codecs/WavCodec.h"
#include "infrastructure/crypto/ChaCha20Cipher.h"
#include "infrastructure/crypto/HmacAuthenticator.h"
#include "infrastructure/crypto/IteratedHashDerivation.h"
#include "infrastructure/crypto/SystemRandomSource.h"
#include "infrastructure/stego/AppendedBlockCarrier.h"
#include "infrastructure/stego/LsbWavCarrier.h"

namespace composition {

class CompositionRoot {
public:

    CompositionRoot(size_t fftSize, size_t bandCount);

    application::LoadTrack& loadTrack() { return *m_loadTrack; }
    application::HideMessage& hideMessage() { return *m_hideMessage; }
    application::RevealMessage& revealMessage() { return *m_revealMessage; }
    application::AnalyzeSpectrum& analyzeSpectrum() { return *m_analyzeSpectrum; }
    application::IAudioPlayer& player() { return m_player; }

    const infrastructure::WavCodec& wavCodec() const { return m_wavCodec; }

private:

    infrastructure::WavCodec m_wavCodec;
    infrastructure::MediaFoundationDecoder m_mediaDecoder;
    infrastructure::WaveOutPlayer m_player;

    infrastructure::SystemRandomSource m_random;
    infrastructure::IteratedHashDerivation m_keyDerivation;
    infrastructure::ChaCha20Cipher m_cipher;
    infrastructure::HmacAuthenticator m_authenticator;

    infrastructure::LsbWavCarrier m_wavCarrier;
    infrastructure::AppendedBlockCarrier m_compressedCarrier;

    std::unique_ptr<application::LoadTrack> m_loadTrack;
    std::unique_ptr<application::HideMessage> m_hideMessage;
    std::unique_ptr<application::RevealMessage> m_revealMessage;
    std::unique_ptr<application::AnalyzeSpectrum> m_analyzeSpectrum;
};

}
