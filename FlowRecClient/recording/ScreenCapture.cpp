#include "ScreenCapture.h"

#include <QObject>
#include <QRect>

#include <string>

#include "DxgiCapture.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <dwmapi.h>
#include <windows.h>

extern "C" {
#include <libavdevice/avdevice.h>
#include <libavformat/avformat.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/opt.h>
}

namespace {

QString windowTitle(HWND hwnd)
{
    const int len = ::GetWindowTextLengthW(hwnd);
    if (len <= 0) return QString();

    std::wstring buffer(static_cast<size_t>(len) + 1, L'\0');
    const int got = ::GetWindowTextW(hwnd, buffer.data(), len + 1);
    if (got <= 0) return QString();
    return QString::fromWCharArray(buffer.data(), got);
}

HWND findTopLevelWindowByTitle(const QString &title)
{
    struct EnumCtx {
        QString title;
        HWND hwnd = nullptr;
    } ctx{ title, nullptr };

    ::EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto *ctx = reinterpret_cast<EnumCtx *>(lParam);
        if (!::IsWindowVisible(hwnd)) return TRUE;
        if (::GetWindow(hwnd, GW_OWNER) != nullptr) return TRUE;

        const LONG exStyle = ::GetWindowLongW(hwnd, GWL_EXSTYLE);
        if (exStyle & WS_EX_TOOLWINDOW) return TRUE;

        if (windowTitle(hwnd) == ctx->title) {
            ctx->hwnd = hwnd;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    return ctx.hwnd;
}

bool windowCaptureRect(const QString &title, QRect *rect, QString *error)
{
    HWND hwnd = findTopLevelWindowByTitle(title);
    if (!hwnd) {
        *error = QObject::tr("Window not found: %1").arg(title);
        return false;
    }
    if (::IsIconic(hwnd)) {
        *error = QObject::tr("Window is minimized: %1").arg(title);
        return false;
    }

    RECT wr{};
    HRESULT hr = ::DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr));
    if (FAILED(hr) || wr.right <= wr.left || wr.bottom <= wr.top) {
        if (!::GetWindowRect(hwnd, &wr) || wr.right <= wr.left || wr.bottom <= wr.top) {
            *error = QObject::tr("Could not read window bounds: %1").arg(title);
            return false;
        }
    }

    const QRect virtualScreen(
        ::GetSystemMetrics(SM_XVIRTUALSCREEN),
        ::GetSystemMetrics(SM_YVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CXVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CYVIRTUALSCREEN));
    const QRect windowRect(
        wr.left,
        wr.top,
        wr.right - wr.left,
        wr.bottom - wr.top);
    const QRect clipped = windowRect.intersected(virtualScreen);
    if (clipped.isEmpty()) {
        *error = QObject::tr("Window is outside the virtual screen: %1").arg(title);
        return false;
    }

    *rect = clipped;
    return true;
}

QRect virtualScreenRect()
{
    return QRect(
        ::GetSystemMetrics(SM_XVIRTUALSCREEN),
        ::GetSystemMetrics(SM_YVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CXVIRTUALSCREEN),
        ::GetSystemMetrics(SM_CYVIRTUALSCREEN));
}

void setDesktopRegionOptions(AVDictionary **opts, const QRect &rect)
{
    av_dict_set_int(opts, "offset_x", rect.x(), 0);
    av_dict_set_int(opts, "offset_y", rect.y(), 0);
    const QByteArray size =
        QByteArray::number(rect.width()) + "x" + QByteArray::number(rect.height());
    av_dict_set(opts, "video_size", size.constData(), 0);
}

}  // namespace

ScreenCapture::ScreenCapture() = default;

ScreenCapture::~ScreenCapture()
{
    close();
}

bool ScreenCapture::open(int framerate)
{
    ScreenCaptureSpec spec;
    spec.mode = ScreenCaptureMode::Desktop;
    spec.framerate = framerate;
    return open(spec);
}

bool ScreenCapture::open(const ScreenCaptureSpec &spec)
{
    close();
    m_backend = spec.backend;

    if (spec.backend == ScreenCaptureBackend::Dxgi) {
        QRect rect;
        switch (spec.mode) {
        case ScreenCaptureMode::Region:
            rect = QRect(spec.regionX, spec.regionY, spec.regionW, spec.regionH);
            break;
        case ScreenCaptureMode::Window:
            if (!windowCaptureRect(spec.windowTitle, &rect, &m_err)) {
                return false;
            }
            break;
        case ScreenCaptureMode::Desktop:
        default:
            rect = virtualScreenRect();
            break;
        }

        m_dxgi = std::make_unique<DxgiCapture>();
        DxgiCapture::Spec dxgiSpec;
        dxgiSpec.captureRect = rect;
        dxgiSpec.framerate = spec.framerate;
        if (!m_dxgi->open(dxgiSpec)) {
            m_err = m_dxgi->lastError();
            close();
            return false;
        }
        m_w = m_dxgi->sourceWidth();
        m_h = m_dxgi->sourceHeight();
        m_pix = m_dxgi->sourcePixelFormat();
        m_timeBase = m_dxgi->sourceTimeBase();
        m_streamIndex = 0;
        return true;
    }

    // Safe to call repeatedly.
    avdevice_register_all();

    const AVInputFormat *ifmt = av_find_input_format("gdigrab");
    if (!ifmt) {
        m_err = QStringLiteral("gdigrab input format not available");
        return false;
    }

    AVDictionary *opts = nullptr;
    av_dict_set_int(&opts, "framerate", spec.framerate, 0);
    // draw_mouse defaults to 1, keep the cursor visible in the capture.

    // Build gdigrab URL + extra options based on the capture mode. Window
    // capture deliberately uses desktop-region capture instead of gdigrab's
    // "title=" input: GPU-composited apps such as Cursor/Electron can produce
    // a black GDI window surface while the composed desktop is visible.
    QByteArray url;
    switch (spec.mode) {
    case ScreenCaptureMode::Region: {
        url = "desktop";
        setDesktopRegionOptions(&opts, QRect(spec.regionX, spec.regionY, spec.regionW, spec.regionH));
        break;
    }
    case ScreenCaptureMode::Window: {
        QRect rect;
        if (!windowCaptureRect(spec.windowTitle, &rect, &m_err)) {
            av_dict_free(&opts);
            return false;
        }
        url = "desktop";
        setDesktopRegionOptions(&opts, rect);
        break;
    }
    case ScreenCaptureMode::Desktop:
    default:
        url = "desktop";
        break;
    }

    AVFormatContext *raw = nullptr;
    int ret = avformat_open_input(&raw, url.constData(), ifmt, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        m_err = ffErr(ret);
        return false;
    }
    m_fmt.reset(raw);

    ret = avformat_find_stream_info(m_fmt.get(), nullptr);
    if (ret < 0) {
        m_err = ffErr(ret);
        close();
        return false;
    }

    // gdigrab exposes a single video stream at index 0.
    for (unsigned i = 0; i < m_fmt->nb_streams; ++i) {
        AVCodecParameters *par = m_fmt->streams[i]->codecpar;
        if (par->codec_type == AVMEDIA_TYPE_VIDEO) {
            m_streamIndex = static_cast<int>(i);
            m_w = par->width;
            m_h = par->height;
            m_pix = static_cast<AVPixelFormat>(par->format);
            m_timeBase = m_fmt->streams[i]->time_base;
            break;
        }
    }

    if (m_streamIndex < 0) {
        m_err = QStringLiteral("No video stream found in gdigrab output");
        close();
        return false;
    }

    return true;
}

void ScreenCapture::close()
{
    m_fmt.reset();
    m_dxgi.reset();
    m_backend = ScreenCaptureBackend::Gdi;
    m_streamIndex = -1;
    m_w = 0;
    m_h = 0;
}

int ScreenCapture::readRawFrame(AVFrame *frame)
{
    if (!m_dxgi) {
        return AVERROR(EINVAL);
    }
    return m_dxgi->readFrame(frame);
}
