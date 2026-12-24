/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

/* VDP 2.16: private ID 0x5a41 ("AZ" on the wire), little-endian lengths.
 * Only VDP_BUF owns the buffer. Entry/exit run outside both frame windows. */
#define AZ_HEADER 23,0,0xa0,'A','Z'
static const uint8_t buf_call[]={AZ_HEADER,1};
static const uint8_t buf_clear[]={AZ_HEADER,2};
static unsigned uploads, buffer_busy;
static uint32_t upload_ticks, upload_bytes;

static int buffer_upload(void) {
    uint8_t write[]={AZ_HEADER,0,(uint8_t)replay_size,(uint8_t)(replay_size>>8)};
    uint32_t start=av_vdp_now();
    if(!buffer_claim('A')) {
        buffer_busy=1;
        return 0;
    }
    submit(buf_clear,sizeof buf_clear);
    submit(write,sizeof write);
    /* flush() already concatenated all geometry chunks in replay[]. */
    submit(replay,replay_size);
    pixel_sync();
    if(sync_error) return 1; /* still owned; clear once during shutdown */
    upload_ticks+=ack.end-start;
    upload_bytes+=2*(6+3)+8+1+sizeof buf_clear+
                  sizeof write+replay_size+FENCE_BYTES;
    uploads++;
    return 1;
}

static void buffer_release(int wait) {
    /* CLEAR follows CALL in the same parser stream. On a fatal GP error
     * do not start another synchronous request during shutdown. */
    cleanup_bytes(buf_clear,sizeof buf_clear);
    if(wait) pixel_sync();
}
