#include "DxgiCapture.h"

#include <QThread>

#include <algorithm>
#include <cstring>
#include <iterator>

extern "C" {
#include <libavutil/error.h>
}

namespace {

QString hresultString(HRESULT hr)
{
    wchar_t *buffer = nullptr;
    const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER
        | FORMAT_MESSAGE_FROM_SYSTEM
        | FORMAT_MESSAGE_IGNORE_INSERTS;
    const DWORD len = ::FormatMessageW(flags,
                                       nullptr,
                                       static_cast<DWORD>(hr),
                                       MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                       reinterpret_cast<wchar_t *>(&buffer),
                                       0,
                                       nullptr);
    QString message = len > 0 && buffer
        ? QString::fromWCharArray(buffer, static_cast<int>(len)).trimmed()
        : QStringLiteral("unknown HRESULT");
    if (buffer) {
        ::LocalFree(buffer);
    }
    return message;
}

QRect rectFromDxgi(const RECT &r)
{
    return QRect(r.left, r.top, r.right - r.left, r.bottom - r.top);
}

int intersectionArea(const QRect &a, const QRect &b)
{
    const QRect r = a.intersected(b);
    return r.isEmpty() ? 0 : r.width() * r.height();
}

QRect virtualScreenRect()
{
    return QRect(
        ::GetSystemMetrics(SM_XVIRTUALSCREEN),
        ::GetSystemMetrics(SM_YVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CXVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CYVIRTUALSCREEN));
}

}  // namespace

DxgiCapture::~DxgiCapture()
{
    close();
}

bool DxgiCapture::open(const Spec &spec)
{
    close();

    m_framerate = spec.framerate > 0 ? spec.framerate : 30;
    QRect desired = spec.captureRect.isEmpty() ? virtualScreenRect() : spec.captureRect;
    desired = desired.intersected(virtualScreenRect());
    if (desired.isEmpty()) {
        m_err = QStringLiteral("DXGI capture rectangle is empty");
        return false;
    }

    constexpr D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };
    D3D_FEATURE_LEVEL selectedLevel{};
    HRESULT hr = ::D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels,
        static_cast<UINT>(std::size(levels)),
        D3D11_SDK_VERSION,
        &m_device,
        &selectedLevel,
        &m_context);
    if (FAILED(hr)) {
        setError(QStringLiteral("D3D11CreateDevice failed"), hr);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
    hr = m_device.As(&dxgiDevice);
    if (FAILED(hr)) {
        setError(QStringLiteral("Query IDXGIDevice failed"), hr);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    hr = dxgiDevice->GetAdapter(&adapter);
    if (FAILED(hr)) {
        setError(QStringLiteral("IDXGIDevice::GetAdapter failed"), hr);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIOutput> bestOutput;
    QRect bestRect;
    int bestArea = 0;
    for (UINT i = 0;; ++i) {
        Microsoft::WRL::ComPtr<IDXGIOutput> output;
        hr = adapter->EnumOutputs(i, &output);
        if (hr == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(hr)) {
            setError(QStringLiteral("IDXGIAdapter::EnumOutputs failed"), hr);
            return false;
        }

        DXGI_OUTPUT_DESC desc{};
        hr = output->GetDesc(&desc);
        if (FAILED(hr)) continue;

        const QRect outputRect = rectFromDxgi(desc.DesktopCoordinates);
        const int area = intersectionArea(desired, outputRect);
        if (area > bestArea) {
            bestArea = area;
            bestRect = outputRect;
            bestOutput = output;
        }
    }

    if (!bestOutput || bestArea <= 0) {
        m_err = QStringLiteral("No DXGI output intersects the capture rectangle");
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIOutput1> output1;
    hr = bestOutput.As(&output1);
    if (FAILED(hr)) {
        setError(QStringLiteral("Query IDXGIOutput1 failed"), hr);
        return false;
    }

    hr = output1->DuplicateOutput(m_device.Get(), &m_duplication);
    if (FAILED(hr)) {
        setError(QStringLiteral("IDXGIOutput1::DuplicateOutput failed"), hr);
        return false;
    }

    m_outputRect = bestRect;
    m_captureRect = desired.intersected(m_outputRect);
    m_width = m_captureRect.width();
    m_height = m_captureRect.height();

    D3D11_TEXTURE2D_DESC stagingDesc{};
    stagingDesc.Width = static_cast<UINT>(m_width);
    stagingDesc.Height = static_cast<UINT>(m_height);
    stagingDesc.MipLevels = 1;
    stagingDesc.ArraySize = 1;
    stagingDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    stagingDesc.SampleDesc.Count = 1;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    hr = m_device->CreateTexture2D(&stagingDesc, nullptr, &m_staging);
    if (FAILED(hr)) {
        setError(QStringLiteral("Create staging texture failed"), hr);
        return false;
    }

    m_lastFrame.resize(m_width * m_height * 4);
    m_timer.start();
    m_nextFrameNs = 0;
    m_framePeriodNs = 1000000000LL / std::max(1, m_framerate);
    return true;
}

void DxgiCapture::close()
{
    m_duplication.Reset();
    m_staging.Reset();
    m_context.Reset();
    m_device.Reset();
    m_lastFrame.clear();
    m_hasLastFrame = false;
    m_width = 0;
    m_height = 0;
    m_nextFrameNs = 0;
}

int DxgiCapture::readFrame(AVFrame *frame)
{
    if (!m_duplication || !m_staging || !frame) {
        return AVERROR(EINVAL);
    }

    pace();

    const bool updated = copyLatestFrame();
    if (!updated) {
        if (!m_err.isEmpty()) {
            return AVERROR(EIO);
        }
        if (!m_hasLastFrame) {
            return AVERROR(EAGAIN);
        }
    }

    if (!copyLastFrameTo(frame)) {
        return AVERROR(EIO);
    }
    drawCursor(frame);
    frame->pts = m_timer.nsecsElapsed();
    return 0;
}

bool DxgiCapture::copyLatestFrame()
{
    m_err.clear();
    DXGI_OUTDUPL_FRAME_INFO frameInfo{};
    Microsoft::WRL::ComPtr<IDXGIResource> resource;
    HRESULT hr = m_duplication->AcquireNextFrame(0, &frameInfo, &resource);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        return false;
    }
    if (hr == DXGI_ERROR_ACCESS_LOST) {
        m_err = QStringLiteral("DXGI desktop duplication access lost");
        return false;
    }
    if (FAILED(hr)) {
        setError(QStringLiteral("AcquireNextFrame failed"), hr);
        return false;
    }

    Microsoft::WRL::ComPtr<ID3D11Texture2D> desktopTexture;
    hr = resource.As(&desktopTexture);
    if (FAILED(hr)) {
        m_duplication->ReleaseFrame();
        setError(QStringLiteral("Query duplicated texture failed"), hr);
        return false;
    }

    D3D11_BOX srcBox{};
    srcBox.left = static_cast<UINT>(m_captureRect.left() - m_outputRect.left());
    srcBox.top = static_cast<UINT>(m_captureRect.top() - m_outputRect.top());
    srcBox.right = srcBox.left + static_cast<UINT>(m_width);
    srcBox.bottom = srcBox.top + static_cast<UINT>(m_height);
    srcBox.front = 0;
    srcBox.back = 1;

    m_context->CopySubresourceRegion(m_staging.Get(), 0, 0, 0, 0, desktopTexture.Get(), 0, &srcBox);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr = m_context->Map(m_staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        m_duplication->ReleaseFrame();
        setError(QStringLiteral("Map staging texture failed"), hr);
        return false;
    }

    const int dstStride = m_width * 4;
    for (int y = 0; y < m_height; ++y) {
        memcpy(m_lastFrame.data() + y * dstStride,
               static_cast<const char *>(mapped.pData) + y * mapped.RowPitch,
               dstStride);
    }
    m_context->Unmap(m_staging.Get(), 0);
    m_duplication->ReleaseFrame();

    m_hasLastFrame = true;
    return true;
}

bool DxgiCapture::copyLastFrameTo(AVFrame *frame)
{
    frame->format = AV_PIX_FMT_BGRA;
    frame->width = m_width;
    frame->height = m_height;
    if (!frame->data[0]) {
        const int ret = av_frame_get_buffer(frame, 32);
        if (ret < 0) {
            m_err = QStringLiteral("DXGI AVFrame buffer allocation failed");
            return false;
        }
    }
    if (av_frame_make_writable(frame) < 0) {
        m_err = QStringLiteral("DXGI AVFrame is not writable");
        return false;
    }

    const int srcStride = m_width * 4;
    for (int y = 0; y < m_height; ++y) {
        memcpy(frame->data[0] + y * frame->linesize[0],
               m_lastFrame.constData() + y * srcStride,
               srcStride);
    }
    return true;
}

void DxgiCapture::drawCursor(AVFrame *frame)
{
    CURSORINFO cursorInfo{};
    cursorInfo.cbSize = sizeof(cursorInfo);
    if (!::GetCursorInfo(&cursorInfo) || !(cursorInfo.flags & CURSOR_SHOWING)) {
        return;
    }

    ICONINFO iconInfo{};
    if (!::GetIconInfo(cursorInfo.hCursor, &iconInfo)) {
        return;
    }

    const int x = cursorInfo.ptScreenPos.x - m_captureRect.x() - static_cast<int>(iconInfo.xHotspot);
    const int y = cursorInfo.ptScreenPos.y - m_captureRect.y() - static_cast<int>(iconInfo.yHotspot);
    if (x >= m_width || y >= m_height || x < -64 || y < -64) {
        if (iconInfo.hbmColor) ::DeleteObject(iconInfo.hbmColor);
        if (iconInfo.hbmMask) ::DeleteObject(iconInfo.hbmMask);
        return;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = m_width;
    bmi.bmiHeader.biHeight = -m_height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = nullptr;
    HDC screenDc = ::GetDC(nullptr);
    HDC memDc = ::CreateCompatibleDC(screenDc);
    HBITMAP bitmap = ::CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap && bits) {
        HGDIOBJ old = ::SelectObject(memDc, bitmap);
        const int stride = m_width * 4;
        for (int row = 0; row < m_height; ++row) {
            memcpy(static_cast<char *>(bits) + row * stride,
                   frame->data[0] + row * frame->linesize[0],
                   stride);
        }
        ::DrawIconEx(memDc, x, y, cursorInfo.hCursor, 0, 0, 0, nullptr, DI_NORMAL);
        for (int row = 0; row < m_height; ++row) {
            memcpy(frame->data[0] + row * frame->linesize[0],
                   static_cast<const char *>(bits) + row * stride,
                   stride);
        }
        ::SelectObject(memDc, old);
    }

    if (bitmap) ::DeleteObject(bitmap);
    if (memDc) ::DeleteDC(memDc);
    if (screenDc) ::ReleaseDC(nullptr, screenDc);
    if (iconInfo.hbmColor) ::DeleteObject(iconInfo.hbmColor);
    if (iconInfo.hbmMask) ::DeleteObject(iconInfo.hbmMask);
}

void DxgiCapture::pace()
{
    if (!m_timer.isValid()) {
        m_timer.start();
        m_nextFrameNs = 0;
    }
    qint64 now = m_timer.nsecsElapsed();
    if (m_nextFrameNs > now) {
        const qint64 sleepMs = (m_nextFrameNs - now) / 1000000;
        if (sleepMs > 0) {
            QThread::msleep(static_cast<unsigned long>(sleepMs));
        }
        while ((now = m_timer.nsecsElapsed()) < m_nextFrameNs) {
            QThread::yieldCurrentThread();
        }
    }
    m_nextFrameNs = std::max(m_nextFrameNs + m_framePeriodNs, m_timer.nsecsElapsed());
}

void DxgiCapture::setError(const QString &context, HRESULT hr)
{
    m_err = QStringLiteral("%1: 0x%2 (%3)")
                .arg(context)
                .arg(static_cast<qulonglong>(static_cast<unsigned long>(hr)), 8, 16, QLatin1Char('0'))
                .arg(hresultString(hr));
}
