"""Build the Qt configuration catalog from this checkout's parsers and examples."""

import json
import re
import sys
from pathlib import Path

root, output = map(Path, sys.argv[1:3])
available = set(sys.argv[3].split(";"))
docs = root / "docs/examples"
config = (docs / "config").read_text()
accounts = (docs / "accounts").read_text()
examples = dict(re.findall(r"^#?([a-z][\w]+)[ \t]+([^\n#]+)", config, re.M))

choices = {
    "poll_method": "epoll,kqueue,poll,select",
    "sip_trans_def": "udp,tcp,tls,ws,wss",
    "transport": "udp,tcp,tls,ws,wss",
    "sip_tls_resumption": "all,none,ids,tickets",
    "rtp_rxmode": "main,thread",
    "net_af": "ipv4,ipv6",
    "ausrc_format": "s16,float,s24_3le",
    "auplay_format": "s16,float,s24_3le",
    "auenc_format": "s16,float,s24_3le",
    "audec_format": "s16,float,s24_3le",
    "videnc_format": "yuv420p,yuyv422,uyvy422,rgb32,argb,rgb565,nv12,nv21,yuv444p,yuv422p",
    "audio_jitter_buffer_type": "off,fixed,adaptive",
    "video_jitter_buffer_type": "off,fixed,adaptive",
    "opus_application": "voip,audio",
    "video_selfview": "window,pip",
    "ctrl_dbus_use": "session,system",
    "sip_autoanswer_method": "rfc5373,call-info,alert-info",
    "answermode": "manual,early,auto,early-audio,early-video",
    "mediaenc": "srtp,srtp-mand,srtp-mandf,dtls_srtp,zrtp",
    "medianat": "stun,turn,ice",
    "inreq_allowed": "yes,no",
    "100rel": "yes,no,required",
    "sip_autoanswer_beep": "off,on,local",
    "dtmfmode": "rtpevent,info,auto",
    "sipnat": "outbound,rport",
    "ice_policy": "all,relay",
    "vidinfo_layout": "top,bottom",
    "statmode_default": "off,call",
    "avformat_pass_through": "yes,no",
    "webrtc_aec_ns": "off,low,moderate,high,veryhigh",
    "webrtc_aec_agc_mode": "adaptive,fixed",
    "avformat_rtsp_transport": "tcp,udp,udp_multicast,http,https",
    "dtls_srtp_use_ec": "prime256v1,secp384r1,secp521r1",
    "aac_aot": "2,5,29,23,39",
    "aac_constantduration": "480,512,1024,2048",
    "aac_samplerate": "8000,11025,12000,16000,22050,24000,32000,44100,48000,64000,88200,96000",
    "aac_channels": "1,2",
    "codec2_mode": "0,1,2,3,4,5,8",
    "opus_ms_channels": "2,4",

}

lookup = re.compile(
    r'\b(?:conf_(get\w*|apply)|conf_get_(range|vidsz))\s*\('
    r'\s*(?:conf_cur\(\)|[^,;{}]+?)\s*,\s*"([\w-]+)"'
)
fields = {}


def field(group, key, kind="", hint=""):
    if key in choices and choices[key]:
        kind = "enum"
    elif examples.get(key, "").strip() in {"yes", "no"} and not kind:
        kind = "bool"
    if key in {"module", "module_app", "module_tmp"}:
        kind = "apply"
    if re.search(r"pass(word)?$|secret$|token$", key):
        kind = "secret"
    if not kind and re.search(r"(?:_file|_path|_dir|_cert|_key|cafile|capath|_aufile)$", key):
        kind = "path"
    fields[group, key] = (kind or "text", choices.get(key, ""), hint.strip())


def scan(group, text):
    for match in lookup.finditer(text):
        operation, alternate, key = match.groups()
        kind = re.sub("^get_", "", operation or alternate or "")
        if kind in {"get", "str"}:
            kind = ""
        field(group if group != "Core" else core_group(key), key, kind, examples.get(key, ""))


def core_group(key):
    if re.search(r"tls|certificate|cafile|capath", key):
        return "TLS & Encryption"
    if key.startswith(("sip", "dns", "net", "filter_registrar")):
        return "Network & SIP"
    if key.startswith(("rtp", "avt")) or "jitter" in key:
        return "RTP & NAT"
    if key.startswith(("audio", "au", "video", "vid")):
        return "Audio & Video"
    return "Core"


for filename in ("config.c", "conf.c", "log.c", "module.c"):
    scan("Core", (root / "src" / filename).read_text())

modules = sorted(path.name for path in (root / "modules").iterdir()
                 if (path / "CMakeLists.txt").is_file())
applications = set()
for module in modules:
    sources = root / "modules" / module
    for source in sorted([*sources.rglob("*.c"), *sources.rglob("*.cpp")]):
        source_text = source.read_text()
        scan(module, source_text)
        if re.search(r'DECL_EXPORTS\([^)]*\)\s*=\s*\{\s*"[^"]+",\s*"application"', source_text):
            applications.add(module)

# Keys selected indirectly in the menu code and config options used before
# module startup cannot be recovered from a literal conf_get call alone.
for key, example in examples.items():
    if any(existing == key for _, existing in fields):
        continue
    group = ("menu" if key.endswith("_aufile") else
             "gzrtp" if key.startswith("zrtp_") else
             "httpreq" if key.startswith("httpreq_") else
             "opus_multistream" if key.startswith("opus_ms_") else
             "debug_cmd" if key.startswith("file_") else core_group(key))
    field(group, key, hint=example)

for key, example in re.findall(r"^#\s*;([\w-]+)=([^\n#]+)", accounts, re.M):
    example = example.strip()
    kind = "bool" if example.replace(" ", "") == "{yes,no}" else ""
    if example.isdigit():
        kind = "u32"
    field("Accounts", key, kind, example)
for index in range(1, 5):
    field("Accounts", "outbound" + str(index))
for key in ("auth_pass", "auth_user", "cert", "stunpass", "uas_pass"):
    if ("Accounts", key) not in fields:
        field("Accounts", key)

def native(value):
    return json.dumps(value, ensure_ascii=True)

lines = ["// Generated from the Baresip checkout. See fields.py.",
         "struct Field { const char *group, *key, *kind, *choices, *example; };",
         "static const Field fields[] = {"]
for (group, key), values in sorted(fields.items()):
    lines.append("    {" + ", ".join(map(native, (group, key, *values))) + "},")
lines.extend(["};", "struct Module { const char *name; bool built, application; };",
              "static const Module modules[] = {"])
for module in modules:
    flags = ["true" if module in available else "false", "true" if module in applications else "false"]
    lines.append("    {" + ", ".join([native(module), *flags]) + "},")
lines.append("};")
output.write_text("\n".join(lines) + "\n")
