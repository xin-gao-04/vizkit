#include <vizkit/topology/EffectLayer.h>
#include <QImage>
#include <QPainter>
#include <QElapsedTimer>
#include <algorithm>
#include <cstdio>

using namespace vizkit::topology;
struct Entry { Halo halo; Flow flow; };
double median(QVector<double>& samples) {
    std::sort(samples.begin(),samples.end());
    const int middle=samples.size()/2;
    return (samples[middle-1]+samples[middle])*.5;
}

double run(const QVector<Entry>& entries,const EffectLayer& layer,bool cached,QRectF visible) {
    QImage image(960,600,QImage::Format_ARGB32_Premultiplied);
    QVector<double> perFrame;
    for(int i=0;i<64;++i) {
        image.fill(Qt::white);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(-visible.topLeft());
        QElapsedTimer t; t.start();
        if(cached) layer.paint(p,visible,100+i*33);
        else {
            for(const auto& e:entries) paintLoadHalo(p,visible,e.halo.center,e.halo.iconRadius,e.halo.percent);
            for(const auto& e:entries) paintPathFlow(p,visible,e.flow.path,100+i*33,e.flow.phaseMs,e.flow.reverse);
        }
        const auto ms=t.nsecsElapsed()/1e6;
        if(i>=8) perFrame.push_back(ms);
    }
    return median(perFrame);
}

void benchHeat(const QVector<Entry>& entries,const QRectF& visible) {
    HeatField heat;
    for(int i=0;i<entries.size();++i) {
        const qreal score=entries[i].halo.percent/100.;
        heat.setNode(i,entries[i].halo.center,score);
        heat.setLink(i,entries[i].flow.path,score);
    }
    QImage image(960,600,QImage::Format_ARGB32_Premultiplied);
    QVector<double> cached, rebuilt;
    for(int i=0;i<25;++i) {
        image.fill(Qt::white);
        const QPointF offset(i%2,0);
        heat.setNode(0,entries[0].halo.center+offset,.6);
        heat.setLink(0,entries[0].flow.path.translated(offset),.6);
        QPainter painter(&image);
        QElapsedTimer timer;
        timer.start();
        heat.paint(painter,visible);
        const double rebuildMs=timer.nsecsElapsed()/1e6;
        timer.restart();
        heat.paint(painter,visible);
        const double cachedMs=timer.nsecsElapsed()/1e6;
        if(i>0) {
            rebuilt.append(rebuildMs);
            cached.append(cachedMs);
        }
    }
    std::printf("%d heat nodes + %d heat links: cached %.3f ms, move one node and link + paint %.3f ms (median)\n",
                entries.size(),entries.size(),median(cached),median(rebuilt));
}
int main() {
    for(int n:{256,2048}) {
        QVector<Entry> entries;
        EffectLayer layer;
        const int width=n==256?16:64;
        for(int i=0;i<n;++i) {
            const QPointF a(10+(i%width)*38,10+(i/width)*36);
            QPainterPath p(a+QPointF(12,0));
            p.lineTo(a+QPointF(18,0)); p.lineTo(a+QPointF(18,10)); p.lineTo(a+QPointF(33,10));
            entries.push_back({{a,14.,20+i%81},{p,97*i,i%3==1}});
            layer.setHalo(i,entries.back().halo);
            layer.setFlow(i,entries.back().flow);
        }
        const QRectF visible(0,0,960,600);
        const double b1=run(entries,layer,false,visible), o1=run(entries,layer,true,visible);
        const double o2=run(entries,layer,true,visible), b2=run(entries,layer,false,visible);
        std::printf("%d halos + %d flows submitted: scalar %.3f ms, cached %.3f ms, %.2fx (mean of 2 median frame paint times)\n",
                    n,n,(b1+b2)*.5,(o1+o2)*.5,(b1+b2)/(o1+o2));
        benchHeat(entries,visible);
    }
}
