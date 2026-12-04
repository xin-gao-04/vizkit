#include <vizkit/topology/EffectLayer.h>
#include <QImage>
#include <QPainter>
#include <cstdio>
using namespace vizkit::topology;

QImage frame(const EffectLayer& layer, qint64 t, unsigned parts) {
    QImage image(200,170,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    layer.paint(p,QRectF(0,0,200,170),t,parts);
    p.end();
    return image;
}
QImage heatFrame(const HeatField& heatMap) {
    QImage image(200,170,QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    heatMap.paint(p,QRectF(0,0,200,170));
    p.end();
    return image;
}
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL: %s\n",#x); return 1; } } while(false)
int main() {
    EffectLayer layer;
    const auto empty=frame(layer,0,All);
    const QPointF center(75,60);
    layer.setHalo(1,{center,16,80});
    const auto glow=frame(layer,0,Halos);
    CHECK(glow!=empty && qAlpha(glow.pixel(75,60))==0);
    CHECK(frame(layer,200,Flows)==empty);
    layer.setHalo(1,{center,16,-1});
    CHECK(frame(layer,0,All)==empty);
    QPainterPath p({20.,120.}); p.lineTo(180,120);
    layer.setFlow(2,{p,0,false});
    const auto forward=frame(layer,510,Flows);
    CHECK(forward!=empty && frame(layer,510,Flows)==forward);
    CHECK(frame(layer,950,Flows)!=forward);
    layer.setFlow(2,{p,0,true});
    CHECK(frame(layer,510,Flows)!=forward);
    layer.removeFlow(2);
    CHECK(frame(layer,0,All)==empty);
    QPainterPath split({10.,100.}); split.lineTo(30,100); split.moveTo(160,100); split.lineTo(180,100);
    layer.setFlow(2,{split,0,false});
    for(int t=0;t<2480;t+=23) CHECK(qAlpha(frame(layer,t,Flows).pixel(95,100))==0);
    layer.clear();
    CHECK(frame(layer,0,All)==empty);
    std::puts("PASS: cached halo and flow");

    HeatField heatMap;
    QPainterPath horizontal(QPointF(20,80)); horizontal.lineTo(180,80);
    QPainterPath vertical(QPointF(100,30)); vertical.lineTo(100,140);
    QPainterPath diagonal(QPointF(50,30)); diagonal.lineTo(150,130);
    heatMap.setLink(1,horizontal,.22);
    heatMap.setLink(2,vertical,.22);
    heatMap.setLink(3,diagonal,.22);
    const auto cool=heatFrame(heatMap);
    int coolPeak=0;
    for(int y=0;y<cool.height();++y) for(int x=0;x<cool.width();++x)
        coolPeak=qMax(coolPeak,qAlpha(cool.pixel(x,y)));
    const auto crossing=cool.pixel(100,80);
    CHECK(qAlpha(crossing)>0 && coolPeak<=12);
    CHECK(qGreen(crossing)>qRed(crossing));
    heatMap.clear();
    QPainterPath elbow(QPointF(20,80)); elbow.lineTo(100,80); elbow.lineTo(100,140);
    heatMap.setLink(1,elbow,1.);
    const auto hot=heatFrame(heatMap);
    const auto hotCenter=hot.pixel(100,80);
    CHECK(qAlpha(hotCenter)>160 && qAlpha(hotCenter)>coolPeak);
    CHECK(qRed(hotCenter)>qGreen(hotCenter));
    CHECK(qAlpha(hot.pixel(100,125))>160 && qAlpha(hot.pixel(114,125))>0);
    CHECK(qAlpha(hot.pixel(114,125))<qAlpha(hot.pixel(100,125)) && !qAlpha(hot.pixel(135,125)));
    std::printf("PASS: heat overlap, palette, full link and falloff (low peak alpha %d, high alpha %d)\n",
                coolPeak,qAlpha(hotCenter));

    heatMap.clear();
    const QPointF oldCenter(35,45), newCenter(160,45);
    QPainterPath oldLink(oldCenter); oldLink.lineTo(100,148);
    QPainterPath newLink(newCenter); newLink.lineTo(100,148);
    heatMap.setNode(1,oldCenter,.9);
    heatMap.setLink(1,oldLink,.8);
    const auto before=heatFrame(heatMap);
    heatMap.setNode(1,newCenter,.9);
    heatMap.setLink(1,newLink,.8);
    const auto after=heatFrame(heatMap);
    CHECK(qAlpha(before.pixel(35,45))>130 && qAlpha(after.pixel(35,45))==0);
    CHECK(qAlpha(before.pixel(160,45))==0 && qAlpha(after.pixel(160,45))>130);
    CHECK(qAlpha(before.pixel(68,97))>100 && qAlpha(after.pixel(68,97))==0);
    CHECK(qAlpha(before.pixel(130,97))==0 && qAlpha(after.pixel(130,97))>100);
    std::puts("PASS: moving a node and its link clears the old background heat");
}
