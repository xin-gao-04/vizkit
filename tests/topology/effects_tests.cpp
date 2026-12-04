#include <vizkit/topology/Effects.h>
#include <QImage>
#include <QPainter>
#include <cstdio>

static QImage frame(qint64 ms, int load, bool flow, bool reverse=false, qreal scale=1.) {
    QImage image(200,170,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(scale,scale);
    const QRectF visible(0,0,200/scale,170/scale);
    vizkit::topology::paintLoadHalo(p,visible,{80,60},16,load);
    if(flow) {
        QPainterPath path(QPointF(15,120));
        path.lineTo(110,120); path.lineTo(110,145); path.lineTo(180,145);
        vizkit::topology::paintPathFlow(p,visible,path,ms,0,reverse);
    }
    p.end();
    return image;
}
static int ink(const QImage& image) {
    int n=0;
    for(int y=0;y<image.height();++y)
        for(int x=0;x<image.width();++x) n+=qAlpha(image.pixel(x,y));
    return n;
}
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL: %s\n",#x); return 1; } } while(false)
int main() {
    CHECK(!ink(frame(0,-1,false)));
    CHECK(!ink(frame(0,19,false)));
    const auto high=frame(0,80,false);
    CHECK(ink(high)>ink(frame(0,30,false)));
    CHECK(qAlpha(high.pixel(80,60))==0);
    CHECK(frame(480,80,true)==frame(480,80,true));
    CHECK(frame(480,80,true)!=frame(980,80,true));
    CHECK(frame(480,-1,true)!=frame(480,-1,true,true));
    CHECK(!ink(frame(480,80,true,false,.15)));
    QImage image(100,100,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setPen(Qt::green); p.setBrush(Qt::magenta);
    vizkit::topology::paintPulseRing(p,{0,0,100,100},{50,50},Qt::red,200);
    CHECK(p.pen().color()==Qt::green && p.brush().color()==Qt::magenta);
    p.end();
    CHECK(ink(image)>0);
    std::puts("PASS: halo threshold/strength/interior; phase/reverse; LOD; painter state");
}
