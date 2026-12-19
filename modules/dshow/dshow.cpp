/**
 * @file dshow.cpp Windows DirectShow video-source
 *
 * Copyright (C) 2010 Alfred E. Heggestad
 * Copyright (C) 2010 Dusan Stevanovic
 */

#include <stdio.h>
#include <new>
#include <re.h>
extern "C" {
  #include <rem_video.h>
}
#include <baresip.h>
#include <commctrl.h>
#include <dshow.h>
#include <dvdmedia.h>

#if defined(_MSC_VER)
#pragma comment(lib, "strmiids.lib")
#endif


/**
 * @defgroup dshow dshow
 *
 * Windows DirectShow video-source
 *
 *
 * References:
 *
 *    http://www.alsa-project.org/main/index.php/Main_Page
 */


#ifndef __ISampleGrabberCB_INTERFACE_DEFINED__
#define __ISampleGrabberCB_INTERFACE_DEFINED__

/* interface ISampleGrabberCB */
/* [unique][helpstring][local][uuid][object] */

EXTERN_C const IID IID_ISampleGrabberCB;

MIDL_INTERFACE("0579154A-2B53-4994-B0D0-E773148EFF85")
ISampleGrabberCB : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE SampleCB(
		double SampleTime,
		IMediaSample *pSample) = 0;

	virtual HRESULT STDMETHODCALLTYPE BufferCB(
		double SampleTime,
		BYTE *pBuffer,
		long BufferLen) = 0;
};

#endif 	/* __ISampleGrabberCB_INTERFACE_DEFINED__ */


#ifndef __ISampleGrabber_INTERFACE_DEFINED__
#define __ISampleGrabber_INTERFACE_DEFINED__

/* interface ISampleGrabber */
/* [unique][helpstring][local][uuid][object] */

EXTERN_C const IID IID_ISampleGrabber;

MIDL_INTERFACE("6B652FFF-11FE-4fce-92AD-0266B5D7C78F")
ISampleGrabber : public IUnknown
{
public:
	virtual HRESULT STDMETHODCALLTYPE SetOneShot(
		BOOL OneShot) = 0;

	virtual HRESULT STDMETHODCALLTYPE SetMediaType(
		const AM_MEDIA_TYPE *pType) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetConnectedMediaType(
		AM_MEDIA_TYPE *pType) = 0;

	virtual HRESULT STDMETHODCALLTYPE SetBufferSamples(
		BOOL BufferThem) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetCurrentBuffer(
		/* [out][in] */ long *pBufferSize,
		/* [out] */ long *pBuffer) = 0;

	virtual HRESULT STDMETHODCALLTYPE GetCurrentSample(
		/* [retval][out] */ IMediaSample **ppSample) = 0;

	virtual HRESULT STDMETHODCALLTYPE SetCallback(
		ISampleGrabberCB *pCallback,
		long WhichMethodToCallback) = 0;
};

DEFINE_GUID(CLSID_SampleGrabber, 0xc1f400a0, 0x3f08, 0x11d3,
	0x9f, 0x0b, 0x00, 0x60, 0x08, 0x03, 0x9e, 0x37);

#endif 	/* __ISampleGrabber_INTERFACE_DEFINED__ */


class Grabber;

static const CLSID null_renderer = {
	0xc1f400a4, 0x3f08, 0x11d3, {0x9f, 0x0b, 0, 0x60, 0x08, 0x03, 0x9e, 0x37}
};

struct vidsrc_st {
	ICaptureGraphBuilder2 *capture;
	IBaseFilter *grabber_filter;
	IBaseFilter *dev_filter;
	IBaseFilter *renderer;
	ISampleGrabber *grabber;
	IMoniker *dev_moniker;
	IGraphBuilder *graph;
	IMediaControl *mc;

	Grabber *grab;

	struct vidsz size;
	bool bottom_up;
	uint8_t *frame_buf;
	vidsrc_frame_h *frameh;
	void *arg;
};


class Grabber : public ISampleGrabberCB {
public:
	Grabber(struct vidsrc_st *st) : src(st) { }
	virtual ~Grabber() { }

	STDMETHOD(QueryInterface)(REFIID InterfaceIdentifier,
				  VOID** ppvObject) throw()
	{
		if (InterfaceIdentifier == IID_ISampleGrabberCB) {
			*ppvObject = (ISampleGrabberCB**) this;
			return S_OK;
		}
		return E_NOINTERFACE;
	}

	STDMETHOD_(ULONG, AddRef)() throw()
	{
		return 2;
	}

	STDMETHOD_(ULONG, Release)() throw()
	{
		return 1;
	}

	STDMETHOD(BufferCB) (double sample_time, BYTE *buf, long buf_len)
	{
		const size_t stride = (size_t)src->size.w * 4;
		const size_t frame_size = stride * src->size.h;
		struct vidframe vidframe;
		uint64_t timestamp = (uint64_t)(sample_time * VIDEO_TIMEBASE);
		if (buf_len < 0 || (size_t)buf_len < frame_size)
			return S_OK;

		if (src->bottom_up) {
			for (unsigned row = 0; row < src->size.h; ++row) {
				memcpy(src->frame_buf + row * stride,
				       buf + (src->size.h - row - 1) * stride,
				       stride);
			}
			buf = src->frame_buf;
		}
		vidframe_init_buf(&vidframe, VID_FMT_RGB32, &src->size, buf);

		if (src->frameh)
			src->frameh(&vidframe, timestamp, src->arg);

		return S_OK;
	}

	STDMETHOD(SampleCB) (double sample_time, IMediaSample *samp)
	{
		(void)sample_time;
		(void)samp;
		return S_OK;
	}

private:
	struct vidsrc_st *src;
};


static struct vidsrc *vsrc;


static int enum_devices(struct vidsrc_st *st, const char *name,
			struct list *dev_list)
{
	ICreateDevEnum *dev_enum = NULL;
	IEnumMoniker *enum_mon = NULL;
	IMoniker *mon = NULL;
	HRESULT res;
	int err = 0;

	res = CoCreateInstance(CLSID_SystemDeviceEnum, NULL,
			       CLSCTX_INPROC_SERVER,
			       IID_ICreateDevEnum, (void**)&dev_enum);
	if (FAILED(res))
		return ENODEV;

	res = dev_enum->CreateClassEnumerator(CLSID_VideoInputDeviceCategory,
					      &enum_mon, 0);
	dev_enum->Release();
	if (res != S_OK)
		return FAILED(res) ? ENODEV : 0;

	while (enum_mon->Next(1, &mon, NULL) == S_OK) {
		IPropertyBag *bag = NULL;
		VARIANT var;
		char dev_name[1024] = {};

		VariantInit(&var);
		res = mon->BindToStorage(NULL, NULL, IID_IPropertyBag,
					 (void **)&bag);
		if (SUCCEEDED(res)) {
			res = bag->Read(L"FriendlyName", &var, NULL);
			if (SUCCEEDED(res) && var.vt == VT_BSTR) {
				WideCharToMultiByte(CP_UTF8, 0, var.bstrVal, -1,
						    dev_name, sizeof(dev_name),
						    NULL, NULL);
			}
			bag->Release();
		}
		VariantClear(&var);

		if (st && (!str_isset(name) || !str_casecmp(name, "nil") ||
			   (*dev_name && !str_casecmp(dev_name, name)))) {
			st->dev_moniker = mon;
			break;
		}
		if (!st && *dev_name)
			err = mediadev_add(dev_list, dev_name);
		mon->Release();
		if (err)
			break;
	}
	enum_mon->Release();
	return err;
}


static int set_available_devices(struct list* dev_list)
{
	return enum_devices(NULL, NULL, dev_list);
}


static int get_device(struct vidsrc_st *st, const char *name)
{
	int err = 0;
	bool found = false;

	if (!st)
		return EINVAL;

	err = enum_devices(st, name, NULL);

	if (err)
		return err;

	if (st->dev_moniker)
		found = true;

	return found? 0 : ENOENT;

}


static int add_sample_grabber(struct vidsrc_st *st)
{
	AM_MEDIA_TYPE mt;
	HRESULT hr;

	hr = CoCreateInstance(CLSID_SampleGrabber, NULL, CLSCTX_INPROC_SERVER,
			      IID_IBaseFilter, (void**) &st->grabber_filter);
	if (FAILED(hr))
		return ENOMEM;

	hr = st->graph->AddFilter(st->grabber_filter, L"Sample Grabber");
	if (FAILED(hr))
		return ENOMEM;

	hr = st->grabber_filter->QueryInterface(IID_ISampleGrabber,
						(void**)&st->grabber);
	if (FAILED(hr))
		return ENODEV;

	hr = st->grabber->SetCallback(st->grab, 1);
	if (FAILED(hr))
		return ENOSYS;

	memset(&mt, 0, sizeof(mt));
	mt.majortype = MEDIATYPE_Video;
	mt.subtype = MEDIASUBTYPE_RGB32;
	hr = st->grabber->SetMediaType(&mt);
	if (FAILED(hr))
		return ENODEV;

	st->grabber->SetOneShot(FALSE);
	st->grabber->SetBufferSamples(FALSE);

	return 0;
}


static void clear_media_type(AM_MEDIA_TYPE *mt)
{
	CoTaskMemFree(mt->pbFormat);
	if (mt->pUnk)
		mt->pUnk->Release();
}


static const BITMAPINFOHEADER *bitmap_header(const AM_MEDIA_TYPE *mt)
{
	if (!mt->pbFormat)
		return NULL;
	if (mt->formattype == FORMAT_VideoInfo &&
	    mt->cbFormat >= sizeof(VIDEOINFOHEADER))
		return &((const VIDEOINFOHEADER *)mt->pbFormat)->bmiHeader;
	if (mt->formattype == FORMAT_VideoInfo2 &&
	    mt->cbFormat >= sizeof(VIDEOINFOHEADER2))
		return &((const VIDEOINFOHEADER2 *)mt->pbFormat)->bmiHeader;
	return NULL;
}


static void config_capture(struct vidsrc_st *st, const struct vidsz *size)
{
	IAMStreamConfig *config = NULL;
	AM_MEDIA_TYPE *best = NULL;
	uint64_t best_distance = UINT64_MAX;
	int count, bytes;

	if (FAILED(st->capture->FindInterface(&PIN_CATEGORY_CAPTURE,
					     &MEDIATYPE_Video, st->dev_filter,
					     IID_IAMStreamConfig,
					     (void **)&config)))
		return;

	if (SUCCEEDED(config->GetNumberOfCapabilities(&count, &bytes)) &&
	    bytes == sizeof(VIDEO_STREAM_CONFIG_CAPS)) {
		for (int index = 0; index < count; ++index) {
			AM_MEDIA_TYPE *mt = NULL;
			VIDEO_STREAM_CONFIG_CAPS caps;
			if (FAILED(config->GetStreamCaps(index, &mt, (BYTE *)&caps)))
				continue;

			const auto *bmp = bitmap_header(mt);
			if (bmp && bmp->biWidth > 0 && bmp->biHeight) {
				const auto width = (int64_t)bmp->biWidth - size->w;
				const auto height = llabs((int64_t)bmp->biHeight) -
						    (int64_t)size->h;
				const auto distance = (uint64_t)(llabs(width) + llabs(height));
				if (distance < best_distance) {
					if (best) {
						clear_media_type(best);
						CoTaskMemFree(best);
					}
					best = mt;
					best_distance = distance;
					continue;
				}
			}
			clear_media_type(mt);
			CoTaskMemFree(mt);
		}
	}
	if (best) {
		config->SetFormat(best);
		clear_media_type(best);
		CoTaskMemFree(best);
	}
	config->Release();
}


static int read_capture_format(struct vidsrc_st *st)
{
	AM_MEDIA_TYPE mt = {};
	if (FAILED(st->grabber->GetConnectedMediaType(&mt)))
		return ENODATA;

	int err = ENOTSUP;
	const auto *bmp = bitmap_header(&mt);
	if (bmp && bmp->biWidth > 0 && bmp->biHeight &&
	    bmp->biBitCount == 32 && mt.subtype == MEDIASUBTYPE_RGB32) {
		st->size.w = bmp->biWidth;
		st->size.h = (unsigned)llabs((int64_t)bmp->biHeight);
		st->bottom_up = bmp->biHeight > 0;
		err = 0;
		if (st->bottom_up) {
			st->frame_buf = (uint8_t *)mem_alloc(
				vidframe_size(VID_FMT_RGB32, &st->size), NULL);
			if (!st->frame_buf)
				err = ENOMEM;
		}
	}
	clear_media_type(&mt);
	return err;
}


static void destructor(void *arg)
{
	struct vidsrc_st *st = (struct vidsrc_st *)arg;

	if (st->mc) {
		st->mc->Stop();
		st->mc->Release();
	}

	if (st->grabber) {
		st->grabber->SetCallback(NULL, 1);
		st->grabber->Release();
	}
	if (st->grabber_filter)
		st->grabber_filter->Release();
	if (st->dev_moniker)
		st->dev_moniker->Release();
	if (st->dev_filter)
		st->dev_filter->Release();
	if (st->renderer)
		st->renderer->Release();
	if (st->capture)
		st->capture->Release();
	if (st->graph)
		st->graph->Release();

	delete st->grab;
	mem_deref(st->frame_buf);
}


static int alloc(struct vidsrc_st **stp, const struct vidsrc *vs,
		 struct vidsrc_prm *prm,
		 const struct vidsz *size,
		 const char *fmt, const char *dev,
		 vidsrc_frame_h *frameh,
		 vidsrc_packet_h  *packeth,
		 vidsrc_error_h *errorh, void *arg)
{
	struct vidsrc_st *st;
	HRESULT hr;
	int err;
	(void)fmt;
	(void)packeth;
	(void)errorh;

	if (!stp || !vs || !prm || !size)
		return EINVAL;

	st = (struct vidsrc_st *) mem_zalloc(sizeof(*st), destructor);
	if (!st)
		return ENOMEM;

	err = get_device(st, dev);
	if (err)
		goto out;

	st->size   = *size;
	st->frameh = frameh;
	st->arg    = arg;

	st->grab = new (std::nothrow) Grabber(st);
	if (!st->grab) {
		err = ENOMEM;
		goto out;
	}

	hr = CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC,
                              IID_IGraphBuilder, (void **) &st->graph);
	if (FAILED(hr)) {
		warning("dshow: alloc: IID_IGraphBuilder failed: %ld\n", hr);
		err = ENODEV;
		goto out;
	}

	hr = CoCreateInstance(CLSID_CaptureGraphBuilder2 , NULL,
			      CLSCTX_INPROC, IID_ICaptureGraphBuilder2,
			      (void **) &st->capture);
	if (FAILED(hr)) {
		warning("dshow: alloc: IID_ICaptureGraphBuilder2: %ld\n", hr);
		err = ENODEV;
		goto out;
	}

	hr = st->capture->SetFiltergraph(st->graph);
	if (FAILED(hr)) {
		warning("dshow: alloc: SetFiltergraph failed: %ld\n", hr);
		err = ENODEV;
		goto out;
	}

	hr = st->dev_moniker->BindToObject(NULL, NULL, IID_IBaseFilter,
				    (void **) &st->dev_filter);
	if (FAILED(hr)) {
		warning("dshow: alloc: bind to base filter failed: %ld\n", hr);
		err = ENODEV;
		goto out;
	}

	hr = st->graph->AddFilter(st->dev_filter, L"Video Capture");
	if (FAILED(hr)) {
		warning("dshow: alloc: VideoCapture failed: %ld\n", hr);
		err = ENODEV;
		goto out;
	}

	config_capture(st, size);
	err = add_sample_grabber(st);
	if (err)
		goto out;

	hr = CoCreateInstance(null_renderer, NULL, CLSCTX_INPROC_SERVER,
			      IID_IBaseFilter, (void **)&st->renderer);
	if (FAILED(hr) || FAILED(st->graph->AddFilter(st->renderer,
						    L"Null Renderer"))) {
		err = ENODEV;
		goto out;
	}

	hr = st->capture->RenderStream(&PIN_CATEGORY_CAPTURE,
				       &MEDIATYPE_Video,
				       st->dev_filter,
				       st->grabber_filter, st->renderer);
	if (FAILED(hr)) {
		warning("dshow: alloc: RenderStream failed\n");
		err = ENODEV;
		goto out;
	}

	err = read_capture_format(st);
	if (err)
		goto out;

	hr = st->graph->QueryInterface(IID_IMediaControl,
				       (void **) &st->mc);
	if (FAILED(hr)) {
		warning("dshow: alloc: IMediaControl failed\n");
		err = ENODEV;
		goto out;
	}

	hr = st->mc->Run();
	if (FAILED(hr)) {
		warning("dshow: alloc: Run failed\n");
		err = ENODEV;
		goto out;
	}

 out:
	if (err)
		mem_deref(st);
	else
		*stp = st;

	return err;
}


static bool com_initialized;


static int module_close(void)
{
	vsrc = (struct vidsrc *) mem_deref(vsrc);
	if (com_initialized) {
		CoUninitialize();
		com_initialized = false;
	}
	return 0;
}


static int module_init(void)
{
	const HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (FAILED(hr) && hr != RPC_E_CHANGED_MODE)
		return ENODATA;

	com_initialized = SUCCEEDED(hr);
	int err = vidsrc_register(&vsrc, baresip_vidsrcl(),
				  "dshow", alloc, NULL);
	if (!err)
		err = set_available_devices(&vsrc->dev_list);
	if (err)
		module_close();

	return err;
}


extern "C" const struct mod_export DECL_EXPORTS(dshow) = {
	"dshow",
	"vidsrc",
	module_init,
	module_close
};
