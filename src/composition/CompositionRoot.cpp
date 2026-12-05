#include "composition/CompositionRoot.h"

namespace composition {

CompositionRoot::CompositionRoot(size_t fftSize, size_t bandCount)
    : m_wavCarrier(m_wavCodec, m_wavCodec) {

    m_loadTrack = std::make_unique<application::LoadTrack>(
        std::vector<const application::IAudioDecoder*>{ &m_wavCodec, &m_mediaDecoder });

    const std::vector<const application::ISecretCarrier*> carriers{
        &m_wavCarrier, &m_compressedCarrier
    };

    m_hideMessage = std::make_unique<application::HideMessage>(
        m_random, m_keyDerivation, m_cipher, m_authenticator, carriers);

    m_revealMessage = std::make_unique<application::RevealMessage>(
        m_keyDerivation, m_cipher, m_authenticator, carriers);

    m_analyzeSpectrum = std::make_unique<application::AnalyzeSpectrum>(fftSize, bandCount);
}

}
