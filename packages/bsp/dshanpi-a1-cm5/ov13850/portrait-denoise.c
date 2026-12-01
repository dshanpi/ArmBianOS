/* Motion-gated temporal denoising of five native, tightly packed NV12 frames.
 * Preserve frame 2 where corresponding patches disagree or leave the image. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

enum { FRAMES = 5, REF = 2, TILE = 32, WEIGHT = 16 };
typedef struct { int x, y, cost; } Match;

static int absi(int x) { return x < 0 ? -x : x; }
static int lesser(int a, int b) { return a < b ? a : b; }
static void down(const uint8_t *in, uint8_t *out, int w, int h, int step)
{
    const int area = step * step;
    for (int y=0; y<h; y+=step) {
        for (int x=0; x<w; x+=step) {
            int sum = 0;
            for (int i=0; i<step; i++)
                for (int k=0; k<step; k++) sum += in[(y+i)*w+x+k];
            *out++ = (uint8_t)((sum+area/2)/area);
        }
    }
}

/* Search a sampled 8 by 8 patch around a displacement predicted at the
 * preceding scale. Distances and the return value use this scale's pixels. */
static Match search(const uint8_t *ref, const uint8_t *other, int w, int h,
                    int x, int y, int pitch, int px, int py, int radius, int step)
{
    int margin = 4*pitch;
    if (x < margin) x=margin;
    if (y < margin) y=margin;
    if (x > w-margin-1) x=w-margin-1;
    if (y > h-margin-1) y=h-margin-1;
    Match best={0,0,INT_MAX};
    for (int dy=py-radius; dy<=py+radius; dy+=step) {
        if (y+dy-margin<0 || y+dy+margin>=h) continue;
        for (int dx=px-radius; dx<=px+radius; dx+=step) {
            if (x+dx-margin<0 || x+dx+margin>=w) continue;
            int cost=absi(dx)+absi(dy);
            for (int i=-4; i<4; i++) {
                const uint8_t *a=ref+(y+i*pitch)*w+x-margin;
                const uint8_t *b=other+(y+i*pitch+dy)*w+x+dx-margin;
                for (int k=0; k<8; k++) cost+=absi(a[k*pitch]-b[k*pitch]);
            }
            if (cost<best.cost) best=(Match){dx,dy,cost};
        }
    }
    return best;
}

int cm5_merge_nv12(const uint8_t **frame, uint8_t *out, int w, int h)
{
    if (!frame || !out || w != 4224 || h != 3136) return -1;
    const int ysize=w*h, bytes=ysize+ysize/2, half=w/2;
    uint8_t *pyr=malloc((size_t)FRAMES*(ysize/4+ysize/64));
    if (!pyr) return -2;
    uint8_t *p2[FRAMES], *p8[FRAMES];
    for (int i=0;i<FRAMES;i++) {
        p2[i]=pyr+i*(ysize/4+ysize/64); p8[i]=p2[i]+ysize/4;
        down(frame[i],p2[i],w,h,2); down(p2[i],p8[i],half,h/2,4);
    }
    memcpy(out,frame[REF],bytes);
    for (int by=0;by<h;by+=TILE) for(int bx=0;bx<w;bx+=TILE) {
        const int bw=lesser(TILE,w-bx), bh=lesser(TILE,h-by);
        uint16_t sum[TILE*TILE]={0}, uvsum[TILE*TILE/2]={0};
        uint8_t wt[TILE*TILE]={0}, uvwt[TILE*TILE/4]={0};
        for (int i=0;i<FRAMES;i++) {
            if (i==REF) continue;
            const int cx=bx+bw/2, cy=by+bh/2;
            Match a=search(p8[REF],p8[i],w/8,h/8,cx/8,cy/8,1,0,0,8,1);
            Match b=search(p2[REF],p2[i],half,h/2,cx/2,cy/2,2,4*a.x,4*a.y,4,2);
            if (b.cost==INT_MAX) continue;
            b=search(p2[REF],p2[i],half,h/2,cx/2,cy/2,2,b.x,b.y,1,1);
            if (b.cost>64*15) continue;
            Match m=search(frame[REF],frame[i],w,h,cx,cy,3,2*b.x,2*b.y,1,1);
            if (m.cost>64*28) continue;
            for(int y=0;y<bh;y+=2) for(int x=0;x<bw;x+=2) {
                const int rx=bx+x,ry=by+y,tx=rx+m.x,ty=ry+m.y;
                if(tx<0 || ty<0 || tx+1>=w || ty+1>=h) continue;
                int ti=ty*w+tx, ri=ry*w+rx;
                const uint8_t *v=frame[i]+ti, *ref=frame[REF]+ri;
                int tmpl=(v[0]+v[1]+v[w]+v[w+1]+2)/4;
                int hp=(ry/2)*half+rx/2;
                int diff=absi(p2[REF][hp]-tmpl);
                int edge=0;
                if(rx>=2 && ry>=2 && rx+3<w && ry+3<h) {
                    edge=absi(p2[REF][hp-1]-p2[REF][hp+1])
                        +absi(p2[REF][hp-half]-p2[REF][hp+half]);
                }
                int uvref=ysize+(ry/2)*w+rx, uvsrc=ysize+(ty/2)*w+(tx&~1);
                int cu=frame[i][uvsrc],cv=frame[i][uvsrc+1];
                int chroma=absi(cu-frame[REF][uvref])+absi(cv-frame[REF][uvref+1]);
                int gate=lesser(WEIGHT,lesser(24-diff,32-chroma/2));
                if(edge>18) gate=lesser(gate,edge>32?4:8);
                if (gate<=0) continue;
                int ui=(y/2)*TILE+x;
                uvsum[ui]+=gate*cu; uvsum[ui+1]+=gate*cv; uvwt[ui/2]+=gate;
                for(int dy=0;dy<2;dy++) for(int dx=0;dx<2;dx++) {
                    int k=(y+dy)*TILE+x+dx, offset=dy*w+dx;
                    int g=lesser(gate,36-absi(v[offset]-ref[offset]));
                    if(g>0){sum[k]+=g*v[offset]; wt[k]+=g;}
                }
            }
        }
        for(int y=0;y<bh;y++) for(int x=0;x<bw;x++) {
            int k=y*TILE+x, at=(by+y)*w+bx+x, den=WEIGHT+wt[k];
            out[at]=(uint8_t)((WEIGHT*frame[REF][at]+sum[k]+den/2)/den);
        }
        for(int y=0;y<bh/2;y++) for(int x=0;x<bw;x++) {
            int k=y*TILE+x, at=ysize+(by/2+y)*w+bx+x, den=WEIGHT+uvwt[k/2];
            out[at]=(uint8_t)((WEIGHT*frame[REF][at]+uvsum[k]+den/2)/den);
        }
    }
    /* Restore modest mid-frequency contrast on the fused luma plane.
     * Two low-pass scales prevent isolated high-frequency speckles from being
     * treated like contours. Chroma and single-pixel detail are left alone. */
    uint8_t *smooth=pyr;
    for(int y=1;y<h-1;y++) for(int x=1;x<w-1;x++) {
        int k=y*w+x;
        smooth[k]=(uint8_t)((4*out[k]+2*(out[k-1]+out[k+1]+out[k-w]+out[k+w])
             +out[k-w-1]+out[k-w+1]+out[k+w-1]+out[k+w+1]+8)/16);
    }
    for(int y=4;y<h-4;y++) for(int x=4;x<w-4;x++) {
        int k=y*w+x;
        int broad=(4*smooth[k]+2*(smooth[k-3]+smooth[k+3]+smooth[k-3*w]+smooth[k+3*w])
                  +smooth[k-3*w-3]+smooth[k-3*w+3]+smooth[k+3*w-3]+smooth[k+3*w+3]+8)/16;
        int diff=(int)smooth[k]-broad;
        if(absi(diff)>3) {
            int correction=lesser(6,(absi(diff)-2)/2);
            int v=out[k]+(diff<0?-correction:correction);
            out[k]=(uint8_t)(v<0?0:(v>255?255:v));
        }
    }
    free(pyr);
    return 0;
}
