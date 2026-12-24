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
    static av_resident_range replay_id={.first=AZ_ID('A'), .count=1, .mode=AV_RESIDENT_CHECKED};
    uint8_t write[]={AZ_HEADER,0,(uint8_t)replay_size,(uint8_t)(replay_size>>8)};
    uint32_t start=av_vdp_now();
    if(!av_resident_group_init(&buffers,&transport,&replay_id,1)) {
        sync_error=RESIDENT_ERROR;
        return 0;
    }
    if(!claim_slot('A')) {
        if(transport.status!=AV_VDP_OK) { sync_error=RESIDENT_ERROR; return 0; }
        object_release(0); /* no confirmed marker, no release fence */
        buffer_busy=1;
        return 0;
    }
    /* flush() already concatenated all geometry chunks in replay[]. */
    if(!av_resident_group_write_spans(&buffers,AZ_ID('A'),buf_clear,write,replay,replay_size)) {
        sync_error=RESIDENT_ERROR;
        return 0;
    }
    pixel_sync();
    if(sync_error) return 1; /* still owned; clear once during shutdown */
    upload_ticks+=ack.end-start;
    upload_bytes+=2*(6+3)+8+1+sizeof buf_clear+
                  sizeof write+replay_size+FENCE_BYTES;
    uploads++;
    return 1;
}
