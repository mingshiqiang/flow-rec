#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QRect>
#include <QString>

#include <wrl/client.h>

#include <d3d11.h>
#include <dxgi1_2.h>

extern "C" {
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
#include <libavutil/rational.h>
}

class DxgiCapture
{
public:
    struct Spec {
        QRect captureRect;
        int framerate = 30;
    };

    DxgiCapture() = default;
    ~DxgiCapture();

    bool open(const Spec &spec);
    void close();

    int readFrame(AVFrame *frame);

    int sourceWidth() const { return m_width; }
    int sourceHeight() const { return m_height; }
    AVPixelFormat sourcePixelFormat() const { return AV_PIX_FMT_BGRA; }
    AVRational sourceTimeBase() const { return AVRational{1, 1000000000}; }
    QString lastError() const { return m_err; }

private:
    bool copyLatestFrame();
    bool copyLastFrameTo(AVFrame *frame);
    void drawCursor(AVFrame *frame);
    void pace();
    void setError(const QString &context, HRESULT hr);

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGIOutputDuplication> m_duplication;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_staging;

    QRect m_outputRect;
    QRect m_captureRect;
    int m_width = 0;
    int m_height = 0;
    int m_framerate = 30;
    bool m_hasLastFrame = false;
    QByteArray m_lastFrame;
    QElapsedTimer m_timer;
    qint64 m_nextFrameNs = 0;
    qint64 m_framePeriodNs = 33333333;
    QString m_err;
};
