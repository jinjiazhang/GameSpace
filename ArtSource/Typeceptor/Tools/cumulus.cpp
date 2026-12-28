// Offline orthographic volume baker. Coordinates in metres, Y increases downward.
// Build with clang++ -std=c++17 -O3 -pthread cumulus.cpp -o /tmp/cumulus
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

namespace {
constexpr int W = 1024, H = 512, D = 228;
float lattice[64][64][64];
float sample(int x, int y, int z) { return lattice[z & 63][y & 63][x & 63]; }
float mix(float a, float b, float t) { return a + t * (b-a); }
float fade(float t) { return t*t*(3-2*t); }
float sat(float t) { return std::clamp(t,0.f,1.f); }

float noise(float x, float y, float z) {
    int i = std::floor(x), j = std::floor(y), k = std::floor(z);
    float a = fade(x-i), b = fade(y-j), c = fade(z-k);
    auto row = [&](int v,int w) { return mix(sample(i,v,w),sample(i+1,v,w),a); };
    return mix(mix(row(j,k),row(j+1,k),b),mix(row(j,k+1),row(j+1,k+1),b),c);
}

struct Puff { float x,y,z,r; };
void render(int seed, uint8_t* out) {
    std::mt19937 rng(82+seed);
    auto randf = [&] { return rng()/4294967296.f; };
    std::vector<Puff> lobes;
    for (int i=0; i<20; ++i) {
        float x = 106 + 42*i + randf()*26;
        float height = 0.6f + 0.4f*std::cos((x-450-125*(seed%3-1))*.008f);
        float r = (53+height*(seed==3 ? 29 : 76)*(.44f+.56f*randf())) *
                  std::min(1.f,std::min(x,1024-x)/210);
        float y = 399-r*.48f-22*randf(), z = 175+randf()*90;
        lobes.push_back({x,y,z,r});
        for(int n=0; n<6; n++) {
            float a = randf()*6.28f, b = randf()*3.14f;
            lobes.push_back({x+r*std::cos(a)*.82f,y-r*std::sin(b)*(.4f+.68f*randf()),
                             z+r*std::sin(a)*.75f,r*(.23f+.52f*randf())});
        }
    }
    std::vector<float> shadow(W*D), next(W*D), field(W*D);
    for (int y=0; y<H; ++y) {
        std::fill(field.begin(),field.end(),-60);
        // Smooth union of the active cross-sections.
        for (auto p: lobes) {
            float dy=y-p.y, m=p.r+60;
            if (std::abs(dy)>=m) continue;
            for(int z=std::max(0,int((p.z-m)/2)); z<std::min(D,int((p.z+m)/2)); ++z) {
                float dz=2*z-p.z, d=dy*dy+dz*dz;
                if (d>=m*m) continue;
                for(int x=std::max(0,int(p.x-m)); x<std::min(W,int(p.x+m)); ++x) {
                    float dx=x-p.x, a=p.r-std::sqrt(dx*dx+d);
                    float& f=field[z*W+x];
                    float blend=std::max(0.f,1-std::abs(a-f)/14);
                    f=std::max(a,f)+3.5f*blend*blend;
                }
            }
        }
        for(int x=0;x<W;++x) {
            float T=1, L=0;
            for(int z=0;z<D;++z) {
                int at=z*W+x;
                float s=0;
                if(x+1<W && z>0)
                    s=mix(mix(shadow[at],shadow[at+1],.85f),
                          mix(shadow[at-W],shadow[at-W+1],.85f),.27f);
                float f=field[at];
                if (f < -45 || y>479) {next[at]=s; continue;}
                float u=x*.018f+seed*9, v=y*.018f, w=z*.036f;
                float n=noise(u*.55f,v*.55f,w*.55f);
                u+=n*.72f; w+=noise(v,w,u)*.39f; v+=noise(w,u,v)*.34f;
                float a=28;
                for(int j=0;j<6;++j) {
                    float q=noise(u,v,w);
                    f+=a*(.34f-std::abs(q)) + a*.37f*q;
                    float t=u; u=1.72f*u+1.17f*v; v=1.72f*v-1.17f*t; w*=2.09f;
                    a*=.56f;
                }
                float cover=std::min({sat((x-6)/58.f),sat((W-x-6)/58.f),sat((y-8)/72.f),
                                     sat((445+22*n-y)/41.f),sat(z/14.f),sat((D-z)/14.f)});
                float rho=.092f*fade(sat((f+15+12*n)/39))*fade(cover);
                next[at]=s+rho*1.35f;
                if (rho<=0 || T<.001f) continue;
                float direct=std::exp(-s), diffuse=std::exp(-.16f*s);
                float dt=1-std::exp(-rho*2);
                L+=T*dt*(.64f*direct+.37f*diffuse+.14f*sat((410-y)/215.f));
                T*=1-dt;
            }
            float light=L/std::max(1-T,.0001f);
            auto byte=[](float t){return uint8_t(255*std::sqrt(sat(t)));};
            auto p=out+(y*W+x)*4;
            p[0]=byte(.13f+.86f*light); p[1]=byte(.18f+.79f*light);
            p[2]=byte(.255f+.665f*light); p[3]=uint8_t(255*(1-T));
        }
        shadow.swap(next);
    }
}
}
int main() {
    std::mt19937 rng(319);
    for(auto& a:lattice) for(auto& b:a) for(float& c:b) c=rng()/2147483648.f-1;
    std::vector<uint8_t> pixels(W*H*16);
    std::vector<std::thread> workers;
    for(int i=0;i<4;i++) workers.emplace_back(render,i,pixels.data()+i*W*H*4);
    for(auto& t:workers)t.join();
    return std::fwrite(pixels.data(),1,pixels.size(),stdout)!=pixels.size();
}
