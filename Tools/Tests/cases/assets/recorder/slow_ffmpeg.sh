#!/bin/sh
# 384: an ffmpeg that starts 0.6 s late, like the first start after a boot (its libraries and the encoder loaded from a cold disk);
# record_start_slow_encoder points CQ_FFMPEG here
sleep 0.6
exec ffmpeg "$@"
