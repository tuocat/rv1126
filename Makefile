RTSP_LIB := librtsp/
LIBS=-Lcontrib/lib/ -L$(RTSP_LIB) -lpthread -Wl,--no-as-needed contrib/lib/libeasymedia.so -ldrm -lrockchip_mpp \
	        -lavformat -lavcodec -lswresample -lavutil -lrtsp\
			-lasound -lv4l2 -lv4lconvert -lrga \
			-lRKAP_ANR -lRKAP_Common -lRKAP_3A \
			-lmd_share -lrkaiq -lod_share -lcrypto -lssl \
			-lrknn_runtime  -lrknn_api  -lrockface -lrockx \
			-lz -lm -lsqlite3 -lOpenVX -lVSC -lGAL -lArchModelSw -lNNArchPerf \
			-lliveMedia -lBasicUsageEnvironment -lUsageEnvironment -lgroupsock 	

rkmedia_vi_venc_rtsp_test:
	arm-linux-gnueabihf-g++ -DRKAIQ -I . -I contrib/include rkmedia_vi_venc_rtsp_test.cc sample_common_isp.cc postprocess.cc $(LIBS) -Wl,-rpath-link,contrib/lib/ -o rtsp_test
