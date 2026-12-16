#ifndef XSPLINEASSET_H
#define XSPLINEASSET_H

#include "xBaseAsset.h"
#include "xMath3.h"

#if RAT || ROTU
class xNurbs : public xBaseAsset
{
    friend void* Spline_Read(void*, U32, void* indata, U32 insize, U32* outsize);

    S32 degree;
    S32 knotMaxIndex;
    S32 controlMaxIndex;
    F32* knot;
    xVec3* control;

public:
    F32 approximate_length(S32 divisions) const;
    S32 find_span(F32 u) const;
    void find_basis_functions(F32 u, S32 i, F32* N) const;
    void find_derivative_basis_functions(F32 u, S32 i, S32 order, F32 ders[5][5]) const;
    F32 start() const;
    F32 end() const;
#if !RAT
    xVec3 evaluate(F32 u) const;
#endif
    void evaluate(F32 u, xVec3& point) const;
    xVec3 evaluate(F32 u, S32 d) const;
    void evaluate(F32 u, S32 d, xVec3& point) const;
    xVec3 project_point(const xVec3& point, F32* u, F32* distance, F32 guess) const;
    xNurbs(S32 degree, S32 knot_count, xVec3* control, F32* knot); // UNUSED
#if RAT
    void getBoundBox(xBox& box) const;
    void AddCrossSectionPos(xVec3& lastPos, xVec3& centerLinePos, F32 halfWidth) const;
    void DrawCrossSection(S32 segments, F32 width) const;
#endif
#if DEBUG || RELEASE
    void Draw(S32 segments) const; // UNUSED
#endif
    U8 circle_intersect(F32& intersect_u, xVec3& intersect_vec, F32 begin_u, F32 end_u, const xVec3& circle_center, F32 circle_radius) const; // UNUSED
    bool advance_u(F32 start_u, F32 distance, bool forward, F32& new_u) const;

    S32 numKnots() const
    {
        return knotMaxIndex + 1;
    }
};
#else
namespace x
{
    struct NURBS : xBaseAsset
    {
        S32 p;
        S32 m;
        S32 n;
        F32* knot;
        xVec3* control;

        F32 approximate_length(S32 divisions); // UNUSED
        S32 find_span(F32 u);
        void find_basis_functions(F32 u, S32 i, F32* N);
        void find_derivative_basis_functions(F32 u, S32 i, S32 order, F32 ders[5][5]);
        F32 start();
        F32 end();
        xVec3 evaluate(F32 u);
        void evaluate(F32 u, xVec3& point);
        xVec3 evaluate(F32 u, S32 d);
        void evaluate(F32 u, S32 d, xVec3& point);
        xVec3 project_point(const xVec3& point, F32* u, F32* distance, F32 guess);
        NURBS(S32 p, S32 knot_count, xVec3* control, F32* knot);
        U8 circle_intersect(F32& intersect_u, xVec3& intersect_vec, F32 begin_u, F32 end_u, const xVec3& circle_center, F32 circle_radius);
        bool advance_u(F32 start_u, F32 distance, bool forward, F32& new_u);
    };
} // namespace x
#endif

#endif
