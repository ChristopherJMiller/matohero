#ifndef DYNO_MANIFOLD_H
#define DYNO_MANIFOLD_H

/* gameapi/DynoSDK/Contact/*.cpp: the manifold builders DynoScene::InitManifoldTable puts in
 * its table, one per pair of shapes. Parameters not worked out yet. */
struct ContactPoint2;
struct Geom;
struct VuVec;

ContactPoint2 *GetManifoldBoxBox(Geom *Box0, Geom *Box1);
ContactPoint2 *GetManifoldBoxEllipse(Geom *Box, Geom *Ellipse);
ContactPoint2 *GetManifoldConvexConvex(Geom *convex0, Geom *convex1);
ContactPoint2 *GetManifoldBoxSphere(Geom *Box, Geom *Sphere);
ContactPoint2 *GetManifoldSphereSphere(Geom *SphereA, Geom *SphereB);
ContactPoint2 *GetManifoldSphereEllipse(Geom *sphere, Geom *ellipse);
ContactPoint2 *GetManifoldSphereCapsule(Geom *sphere, Geom *capsule);
ContactPoint2 *GetManifoldTerrainBox(Geom *terrain, Geom *box);
ContactPoint2 *GetManifoldTerrainSphere(Geom *terrain, Geom *sphere);
ContactPoint2 *GetManifoldTerrainEllipse(Geom *terrain, Geom *ellipse);
ContactPoint2 *GetManifoldTerrainConvex(Geom *terrain, Geom *convex);
ContactPoint2 *GetManifoldEllipseEllipse(Geom *EllipseA, Geom *EllipseB);
ContactPoint2 *GetManifoldCapsuleCapsule(Geom *CapsuleA, Geom *CapsuleB);
ContactPoint2 *GetManifoldBoxMesh(Geom *mesh, Geom *box);
ContactPoint2 *GetManifoldSphereMesh(Geom *mesh, Geom *sphere);
ContactPoint2 *GetManifoldEllipseMesh(Geom *mesh, Geom *ellipse);

/* One triangle against a shape, appending to the manifold. The ellipse and box callers pass the corners
 * in reverse order (C, B, A); the box takes terrain and index in the other order. */
void GetManifoldTriangleEllipse(ContactPoint2 *&Manifold, VuVec &A, VuVec &B, VuVec &C, Geom *Ellipse, int Index, int Terrain);
void GetManifoldTriangleSphere(ContactPoint2 *&Manifold, VuVec &A, VuVec &B, VuVec &C, Geom *Sphere, int Index, int Terrain);
void GetManifoldTriangleBox(ContactPoint2 *&Manifold, VuVec &A, VuVec &B, VuVec &C, Geom *Box, int Terrain, int Index);

#endif
