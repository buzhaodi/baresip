#include "settingslabels.h"

#include <QHash>

QString fieldLabel(const QString &key)
{
    static const QHash<QString, QString> labels = {
        {"100rel","可靠临时响应（100rel）"}, {"answerdelay","自动应答延时（毫秒）"},
        {"answermode","应答方式"}, {"audio_codecs","音频编解码器优先级"},
        {"audio_player","音频输出设备"}, {"audio_source","麦克风输入设备"},
        {"autelev_pt","账号 DTMF 负载类型"}, {"auth_pass","验证密码"}, {"auth_user","验证用户名"},
        {"call_transfer","允许转接"}, {"catchall","匹配未知被叫"}, {"cert","账号 TLS 证书"},
        {"check_origin","检查请求来源"}, {"dtmfmode","DTMF 发送方式"}, {"extra","附加账号参数"},
        {"fbregint","备用注册间隔（秒）"}, {"inreq_allowed","允许入站请求"},
        {"mediaenc","媒体加密方式"}, {"medianat","媒体 NAT 穿透方式"},
        {"mwi","语音信箱通知"}, {"natpinhole","开启 NAT 通孔"},
        {"outbound","出站代理"}, {"outbound1","第一个出站代理"}, {"outbound2","第二个出站代理"},
        {"outbound3","第三个出站代理"}, {"outbound4","第四个出站代理"}, {"prio","账号优先级"},
        {"ptime","音频打包时长（毫秒）"}, {"pubint","状态发布间隔（秒）"},
        {"regint","注册有效期（秒，0 为不注册）"}, {"regq","注册联系地址权重"},
        {"rtcp_mux","复用 RTP 和 RTCP 端口"}, {"rwait","注册重试间隔"},
        {"sip_autoanswer","允许 SIP 自动应答"}, {"sip_autoanswer_beep","自动应答提示音"},
        {"sip_autoredirect","自动处理重定向"}, {"sipnat","SIP NAT 穿透方式"},
        {"stunpass","STUN/TURN 密码"}, {"stunserver","STUN/TURN 服务器"}, {"stunuser","STUN/TURN 用户名"},
        {"tcpsrcport","SIP TCP 源端口"}, {"transport","传输协议"}, {"uas_pass","入站验证密码"},
        {"uas_user","入站验证用户名"}, {"video_codecs","视频编解码器优先级"},
        {"video_display","外部视频显示器（CLI）"}, {"video_source","视频输入（驱动,设备）"},
        {"x_headers","自定义 SIP 请求头"}, {"audec_format","音频解码采样格式"},
        {"audio_alert","提示音输出设备"}, {"audio_buffer","音频接收缓冲（毫秒）"},
        {"audio_level","发送音量级别"}, {"audio_path","提示音目录"},
        {"audio_telev_multirate","按编解码器速率发送 DTMF"}, {"audio_telev_pt","默认 DTMF 负载类型"},
        {"auenc_format","音频编码采样格式"}, {"auplay_channels","播放声道数"},
        {"auplay_format","播放采样格式"}, {"auplay_srate","播放采样率"},
        {"ausrc_channels","录音声道数"}, {"ausrc_format","录音采样格式"}, {"ausrc_srate","录音采样率"},
        {"videnc_format","视频编码像素格式"}, {"video_bitrate","视频编码码率"},
        {"video_burst_bits","视频发送突发位数"}, {"video_fps","视频帧率"},
        {"video_fullscreen","外部视频全屏（CLI）"}, {"video_sendrate","视频发送限速"},
        {"video_size","视频分辨率"}, {"call_accept","由 SIP 核心接收来电"},
        {"call_hold_other_calls","接听时保持其它通话"}, {"call_local_timeout","来电超时（秒）"},
        {"call_max_calls","最大并行通话数（0 为不限）"}, {"module","媒体与驱动模块"},
        {"module_app","应用模块"}, {"module_path","模块目录"}, {"dns_fallback","备用 DNS"},
        {"dns_getaddrinfo","使用系统域名解析"}, {"dns_server","DNS 服务器"},
        {"filter_registrar","注册允许的传输协议"}, {"net_af","IP 地址族"}, {"net_interface","绑定网卡"},
        {"sip_cuser_random","随机化 SIP Contact 用户名"}, {"sip_listen","SIP 监听地址和端口"},
        {"sip_tos","SIP 流量服务类型（TOS）"}, {"sip_trans_def","默认 SIP 传输协议"},
        {"sip_transports","可用 SIP 传输协议"}, {"sip_verify_client","验证 TLS 客户端证书"},
        {"sip_verify_server","验证 TLS 服务器证书"}, {"sip_cafile","CA 证书文件"},
        {"sip_capath","CA 证书目录"}, {"sip_certificate","客户端证书与私钥文件"},
        {"sip_tls_resumption","TLS 会话恢复方式"}, {"avt_bundle","复用音视频传输（BUNDLE）"},
        {"rtp_bandwidth","RTP 带宽范围"}, {"rtp_ports","RTP 端口范围"}, {"rtp_rxmode","RTP 接收线程"},
        {"rtp_stats","记录 RTP 统计"}, {"rtp_timeout","RTP 无数据超时（秒）"},
        {"rtp_tos","音频 RTP 流量服务类型（TOS）"}, {"rtp_video_tos","视频 RTP 流量服务类型（TOS）"},
        {"aac_aot","AAC 音频对象类型"}, {"aac_bitrate","AAC 码率"}, {"aac_channels","AAC 声道数"},
        {"aac_constantduration","AAC 固定帧时长"}, {"aac_samplerate","AAC 采样率"},
        {"augain","麦克风增益倍率"}, {"avcodec_h264dec","H.264 解码器"}, {"avcodec_h264enc","H.264 编码器"},
        {"avcodec_h265dec","H.265 解码器"}, {"avcodec_h265enc","H.265 编码器"},
        {"avcodec_hwaccel","硬件加速方式"}, {"avcodec_keyint","关键帧间隔（秒）"},
        {"avcodec_profile_level_id","H.264 档次和级别"}, {"avformat_decoder","采集解码器"},
        {"avformat_hwaccel","采集硬件加速"}, {"avformat_inputformat","采集输入格式"},
        {"avformat_pass_through","直接转发编码数据"}, {"avformat_rtsp_transport","RTSP 传输协议"},
        {"codec2_mode","Codec2 编码模式"}, {"cons_listen","控制台监听地址"},
        {"ctrl_dbus_use","D-Bus 类型"}, {"ctrl_tcp_listen","TCP 控制监听地址"},
        {"file_ausrc","播放文件的音频源"}, {"file_channels","音频文件声道数"}, {"file_srate","音频文件采样率"},
        {"dtls_srtp_use_ec","DTLS 椭圆曲线"}, {"evdev_device","事件输入设备"},
        {"gtk_clean_number","清理拨号号码"}, {"gtk_use_status_icon","显示系统托盘图标"},
        {"gtk_use_window","显示 GTK 窗口"}, {"zrtp_hash","发送 ZRTP 哈希"},
        {"http_listen","HTTP 监听地址"}, {"httpreq_ca","HTTP CA 证书"},
        {"httpreq_cert","HTTP 客户端证书"}, {"httpreq_dns","HTTP DNS 服务器"},
        {"httpreq_hostname","HTTP 主机名"}, {"httpreq_key","HTTP 私钥文件"}, {"ice_policy","ICE 候选策略"},
        {"jack_client_name","JACK 客户端名"}, {"jack_connect_ports","自动连接 JACK 端口"},
        {"jack_server_name","JACK 服务名"}, {"busy_aufile","忙音文件"},
        {"callwaiting_aufile","呼叫等待提示音文件"}, {"error_aufile","错误提示音文件"},
        {"hangup_aufile","挂断提示音文件"}, {"menu_clean_number","清理拨号号码"},
        {"menu_max_earlyaudio","早期媒体音频并发上限"}, {"menu_max_earlyvideo_rx","早期视频接收上限"},
        {"menu_max_earlyvideo_tx","早期视频发送上限"}, {"menu_message_tone","播放消息提示音"},
        {"notfound_aufile","号码不存在提示音文件"}, {"redial_attempts","自动重拨次数"},
        {"redial_delay","重拨间隔（秒）"}, {"ring_aufile","来电铃声文件"}, {"ringback_aufile","回铃音文件"},
        {"ringback_disabled","禁用本地回铃音"}, {"sip_autoanswer_aufile","自动接听提示音文件"},
        {"sip_autoanswer_method","SIP 自动应答头字段"}, {"statmode_default","默认统计显示模式"},
        {"mixausrc_wish_size","混音缓冲目标大小"}, {"mqtt_basetopic","MQTT 基础主题"},
        {"mqtt_broker_cafile","MQTT CA 证书"}, {"mqtt_broker_clientid","MQTT 客户端 ID"},
        {"mqtt_broker_host","MQTT 服务器"}, {"mqtt_broker_password","MQTT 密码"},
        {"mqtt_broker_port","MQTT 端口"}, {"mqtt_broker_user","MQTT 用户名"},
        {"mqtt_publishtopic","MQTT 发布主题"}, {"mqtt_subscribetopic","MQTT 订阅主题"},
        {"natpmp_server","NAT-PMP 网关"}, {"netroam_interval","网络漫游检测间隔"},
        {"opus_application","Opus 使用场景"}, {"opus_bitrate","Opus 码率"}, {"opus_cbr","固定码率"},
        {"opus_complexity","编码复杂度"}, {"opus_dtx","静音时停止发包"},
        {"opus_inbandfec","启用带内前向纠错"}, {"opus_mirror","镜像对端参数"},
        {"opus_packet_loss","预期丢包率"}, {"opus_samplerate","Opus 采样率"},
        {"opus_sprop_stereo","声明发送立体声"}, {"opus_stereo","允许立体声"},
        {"opus_ms_c_streams","耦合流数"}, {"opus_ms_channels","总声道数"}, {"opus_ms_streams","音频流数"},
        {"pcp_server","PCP 服务器"}, {"selfview_size","本地预览尺寸"}, {"video_selfview","本地预览方式"},
        {"snd_path","录音文件目录"}, {"vidinfo_layout","视频信息布局"},
        {"vp8_enc_cpuused","VP8 编码速度"}, {"vp8_enc_threads","VP8 编码线程数"},
        {"vumeter_stderr","在标准错误输出音量"}, {"zrtp_parallel","并行启动 ZRTP"},
        {"webrtc_aec_agc","自动增益控制"}, {"webrtc_aec_agc_limiter","启用增益限制器"},
        {"webrtc_aec_ns","噪声抑制级别"}, {"webrtc_aec_agc_mode","自动增益模式"},
        {"webrtc_aec_agc_target_level","自动增益目标电平"}, {"webrtc_aec_agc_compression_gain","自动增益压缩增量"}
    };
    if (key.contains("_jitter_buffer_")) {
        const auto media = key.startsWith("audio") ? QStringLiteral("音频") : QStringLiteral("视频");
        if (key.endsWith("_type")) return media + "抖动缓冲模式";
        if (key.endsWith("_size")) return media + "抖动缓冲容量（包）";
        return media + "抖动缓冲延时（毫秒）";
    }
    return labels.value(key, QStringLiteral("参数：%1").arg(key));
}

QString optionLabel(const QString &value)
{
    static const QHash<QString, QString> labels = {
        {"yes","是"}, {"no","否"}, {"on","开启"}, {"off","关闭"}, {"all","全部"},
        {"none","无"}, {"required","必须"}, {"manual","手动"}, {"auto","自动"},
        {"early","早期媒体"}, {"early-audio","早期音频"}, {"early-video","早期视频"},
        {"local","本地提示音"}, {"fixed","固定"}, {"adaptive","自适应"},
        {"ids","会话标识"}, {"tickets","会话票据"}, {"window","独立窗口"}, {"pip","画中画"},
        {"main","主线程"}, {"thread","独立线程"}, {"system","系统总线"}, {"session","会话总线"},
        {"voip","语音"}, {"audio","通用音频"}, {"info","SIP INFO"}, {"rtpevent","RTP 事件"},
        {"relay","仅使用中继"}, {"top","顶部"}, {"bottom","底部"}, {"call","通话中显示"},
        {"outbound","SIP Outbound"}, {"rport","对称响应端口（rport）"}, {"low","低"}, {"moderate","中"}, {"high","高"}, {"veryhigh","很高"}, {"udp_multicast","UDP 组播"},
        {"s16","16 位整数"}, {"s32","32 位整数"}, {"float","浮点"}, {"s24_3le","24 位整数"}
    };
    return labels.value(value, value);
}
