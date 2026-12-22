// The faceted surface must always cover exactly the existing collision rim.
#include "asteroidSurface.hpp"
#include <cassert>
#include <cstdio>

using namespace rockSurface;

template<std::size_t N, std::size_t M, std::size_t F>
static void check(AsteroidSize size, const Vector2 (&rim)[N],
                  const Vector3 (&ridges)[M], const Face (&faces)[F]) {
    // Internal edges cancel in pairs. Only the original perimeter, including
    // the deep notch in the medium asteroid, may be left unpaired.
    int edges[N+M][N+M]{};
    auto edge=[&](int a,int b) {
        assert(a<int(N+M) && b<int(N+M));
        ++edges[a][b];
        --edges[b][a];
    };
    for (auto f:faces) {
        edge(f.a,f.b);
        edge(f.b,f.c);
        edge(f.c,f.a);
    }
    for (std::size_t i=0;i<N;++i) edge((i+1)%N,i);
    for (auto& row:edges) for (auto count:row) assert(count==0);

    Asteroid rock{};
    rock.size=size;
    rock.radius=17.f*size;
    rock.rotationSpeed=-111;
    rock.position={1731.f,676.f};
    rock.velocity={310.f,9.f};
    const float scale=.84f;
    for (int step=0;step<360;++step) {
        rock.age=step*.025f;
        rock.rotation=rock.age*rock.rotationSpeed;
        rock.kind=step%2 ? AsteroidKind::Meteor : AsteroidKind::Rock;
        rock.hitFlashTimer=step%5 ? 0.f : .15f;
        const auto points=project(rock,scale,rim,ridges);
        for (std::size_t i=0;i<N;++i) {
            const auto p=Vector2Add(rock.position,Vector2Scale(Vector2Rotate(rim[i],rock.rotation*DEG2RAD),scale));
            assert(Vector2Distance(p,{points[i].x,points[i].y})<.001f);
        }
        int count=0;
        triangles(rock,scale,[&](Vector3 a,Vector3 b,Vector3 c,Color tint) {
            // A folded triangle would disappear under back-face culling.
            assert(Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a)).z>0);
            assert(tint.a==255);
            if (rock.hitFlashTimer>0) assert(ColorIsEqual(tint,WHITE));
            ++count;
        });
        assert(count==int(F));
    }
}

int main() {
    check(SMALL,smallOutline,smallRidges,smallFaces);
    check(MEDIUM,mediumOutline,mediumRidges,mediumFaces);
    check(LARGE,largeOutline,largeRidges,largeFaces);
    std::puts("Arcade rock surfaces match all three collision outlines");
}
