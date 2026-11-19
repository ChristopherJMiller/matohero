#ifndef DYNO_MANIFOLD_H
#define DYNO_MANIFOLD_H

/* gameapi/DynoSDK/Contact/*.cpp: the manifold builders DynoScene::InitManifoldTable puts in
 * its table, one per pair of shapes. Parameters not worked out yet. */
struct ContactPoint2;

ContactPoint2 *GetManifoldBoxBox();
ContactPoint2 *GetManifoldBoxEllipse();
ContactPoint2 *GetManifoldConvexConvex();
ContactPoint2 *GetManifoldBoxSphere();
ContactPoint2 *GetManifoldSphereSphere();
ContactPoint2 *GetManifoldSphereEllipse();
ContactPoint2 *GetManifoldSphereCapsule();
ContactPoint2 *GetManifoldTerrainBox();
ContactPoint2 *GetManifoldTerrainSphere();
ContactPoint2 *GetManifoldTerrainEllipse();
ContactPoint2 *GetManifoldTerrainConvex();
ContactPoint2 *GetManifoldEllipseEllipse();
ContactPoint2 *GetManifoldCapsuleCapsule();
ContactPoint2 *GetManifoldBoxMesh();
ContactPoint2 *GetManifoldSphereMesh();
ContactPoint2 *GetManifoldEllipseMesh();

#endif
