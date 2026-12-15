
#pragma once

#include "tachyon_primitive_math.h"

// Make sure math structs are tightly packed for easy use with serialization
#pragma pack(push, 1)

namespace tyon
{
    /** Types & Templates */

        // Trigonometry
        TYON_CUDA_SHARED
        PROC sinus(const f32 a) -> f32;

        TYON_CUDA_SHARED
        PROC sinus(const f64 a) -> f64;

        TYON_CUDA_SHARED
        PROC cosinus(const f32 a) -> f32;

        TYON_CUDA_SHARED
        PROC cosinus(const f64 a) -> f64;

        TYON_CUDA_SHARED
    constexpr
    PROC matrix_transform( transform_3d arg) -> matrix4_f32
    {
        auto t = arg.translation;
        auto r = arg.rotation;
        auto s = arg.scale;
        // // Euler Combined 3 Axis Translation Rotation Scale Matrix
        return matrix4_f32 {
            // Row 1
            s.x * ( cosf(r.y)*cosf(r.z) ),
            s.y * ( cosf(r.x)*sinf(r.z) + cosf(r.z)*sinf(r.x)*sinf(r.y) ),
            s.z * ( sinf(r.x)*sinf(r.z) - cosf(r.x)*cosf(r.z)*sinf(r.y) ),
            t.x,
            // Row 2
            s.x * ( -cosf(r.y)*sinf(r.z) ),
            s.y * ( cosf(r.x)*cosf(r.z) - sinf(r.x)*sinf(r.y)*sinf(r.z) ),
            s.z * ( cosf(r.x)*sinf(r.y)*sinf(r.z) + cosf(r.z)*sinf(r.x) ),
            t.y,
            // Row 3
            s.x * ( sinf(r.y) ),
            s.y * ( -cosf(r.y)*sinf(r.x) ),
            s.z * ( cosf(r.x)*cosf(r.y) ),
            t.z,
            // Row 4
            0, 0, 0, 1
        };
    }

    constexpr
    PROC matrix_unreal_to_opengl() -> matrix4_f32
    {   return  { 1., 0., 0., 0.,
                  0., 0., 1., 0.,
                  0., -1., 0., 0.,
                  0., 0., 0., 1. };
    }

    /* x+ to z+ (forward)
       y+ to x+ (right)
       z+ to y- (up)

       NOTE: I got this very wrong before, I was trying to remap the xyz
       coordinates into their respective positions in Vulkan NDC coordinates,
       flipping the axis as necessary, this is NOT what I should have been doing. I
       should have been swapping the axis based on the *cardinal directions* I
       wanted. You may consider this North, West and Up, but in our semantics (and
       industry semantics) it is Forward-Right-Up (xyz in our system, z -y x in
       Vulkan NDC). Getting this wrong lead to the camera being rotated 90 degrees,
       and it is not trivial to debug why this is the case. */
    constexpr
    PROC matrix_unreal_to_vulkan() -> matrix4_f32
    {   return { 0., 1.,  0., 0.,
                 0., 0., -1., 0.,
                 1., 0.,  0., 0.,
                 0., 0.,  0., 1. };
    }

    constexpr
    PROC matrix_convert_unreal_to_vulkan( matrix4_f32 arg ) -> matrix4_f32
    {   return matrix_unreal_to_vulkan() * arg; }

//     PROC matrix_rotation_arbitrary( vf3) -> matrix4_f32
// {
//     matrix{ cosf(ar) + (a.x*a.x) * (1 - cosf(ar)),
//         a.x*a.y * (1 - cosf(ar)) - a.z*sinf(ar),
//         a.x*a.z * (1 - cosf(ar)) + a.y*sinf(ar),
//         0,

//         a.y*a.x * (1 - cosf(ar)) + a.z*sinf(ar),
//         cosf(ar) + (a.y*a.y) * (1 - cosf(ar)),
//         a.y*a.z * (1 - cosf(ar)) - a.x*sinf(ar),
//         0,

//         a.z*a.x * (1 - cosf(ar)) - a.y*sinf(ar),
//         a.z*a.y * (1 - cosf(ar)) + a.z*sinf(ar), // <-- see note below
//         cosf(ar) + (a.z*a.z) * (1 - cosf(ar)),
//         0,

//         0, 0, 0, 1 };
// }

    constexpr
    PROC matrix_translation( v3_f32 arg) -> matrix4_f32
    {   auto t = arg;
        return matrix4_f32 { 1.0, 0.0, 0.0, t.x,
                             0.0, 1.0, 0.0, t.y,
                             0.0, 0.0, 1.0, t.z,
                             0.0, 0.0, 0.0, 1.0 };
    }

    // NOTE: Needs custom function to be constexpr
    constexpr
    PROC matrix_rotation( v3_f32 arg ) -> matrix4_f32
    {
        v3_f32 r = arg;
        // // Euler Combined 3 Axis Rotation Matrix (Row-Major)
        return matrix4_f32 {
            // Row 1
            cosf(r.y)*cosf(r.z),
            cosf(r.x)*sinf(r.z) + cosf(r.z)*sinf(r.x)*sinf(r.y),
            sinf(r.x)*sinf(r.z) - cosf(r.x)*cosf(r.z)*sinf(r.y),
            0,
            // Row 2
            -cosf(r.y)*sinf(r.z),
            cosf(r.x)*cosf(r.z) - sinf(r.x)*sinf(r.y)*sinf(r.z),
            cosf(r.x)*sinf(r.y)*sinf(r.z) + cosf(r.z)*sinf(r.x),
            0,
            // Row 3
            sinf(r.y),
            -cosf(r.y)*sinf(r.x),
            cosf(r.x)*cosf(r.y),
            0,
            // Row 4
            0, 0, 0, 1 };
    }

    constexpr
    PROC matrix_scale( v3_f32 arg ) -> matrix4_f32
    {   auto s = arg;
        return matrix4_f32 { s.x, 0.0, 0.0, 0.0,
                             0.0, s.y, 0.0, 0.0,
                             0.0, 0.0, s.z, 0.0,
                             0.0, 0.0, 0.0, 1.0 };
    }

    // constexpr
    // PROC matrix_shear( v3_f32 arg ) -> matrix4_f32
    // {
    //     return matrix4_f32 { 1.0, 0.0, 0.0, 0.0,
    //                          0.0, 1.0, 0.0, 0.0,
    //                          0.0, 0.0, 1.0, 0.0,
    //                          0.0, 0.0, 0.0, 1.0 };
    // }

    constexpr
    PROC matrix_transform_v3( matrix4_f32 transform, v3_f32 point ) -> v3_f32
    {   return (transform * v4_f32 { point, 1.0f }).xyz(); }

    /** Ignores translation since its a direction vector */
    constexpr
    PROC matrix_transform_direction_v3( matrix4_f32 transform, v3_f32 direction ) ->v3_f32
    {   return (transform * v4_f32 { direction, 1.0f }).xyz(); }

    constexpr
    PROC matrix_rotate_v3( v3_f32 rotation, v3_f32 target ) -> v3_f32
    {   return matrix_transform_v3( matrix_rotation( rotation ), target ); }

    // constexpr
    // PROC matrix_project_v3( )

    struct scene_camera
    {
        transform_3d transform;
        v2_f32 sensor_size;
        f32 near_clip;
        f32 far_clip;

        /** NOTE: Direction vector functions incoherent for objects that aren't
         * in the local space of the camera, which is to say parented to the
         * camera. Transform it into world space if you want real usage */
        /** Create local normalized foward vector */

        constexpr PROC forward() -> v3_f32
        {   return matrix_rotate_v3( transform.rotation , world_forward() ); }
        // Create local normalized up vector
        // constexpr PROC up() -> v3_f32
        // {   return matrix_transform_v3( matrix_rotation( transform.rotation ), world_up() ); }
        // // Create local normalized right vector
        // constexpr PROC right() -> v3_f32
        // {   return matrix_transform_v3( matrix_rotation( transform.rotation ) * world_right() ); }
        // constexpr PROC backward() -> v3_f32
        // {   return matrix_transform_v3( matrix_rotation( transform.rotation ) * world_backward() ); }
        // // Create local normalized up vector
        // constexpr PROC down() -> v3_f32
        // {   return matrix_transform_vv3( matrix_rotation( transform.rotation ) * world_down() ); }
        // // Create local normalized right vector
        // constexpr PROC left() -> v3_f32
        // {   return matrix_rotation( transform.rotation ) * world_left(); }
    };

    /** (Inverse Translation * Inverse Rotation) */
    constexpr
    PROC matrix_view( transform_3d arg ) -> matrix4_f32
    {   return matrix_translation( -arg.translation ) *
        transpose_matrix( matrix_rotation( arg.rotation) ) ;
        }

    constexpr
    PROC matrix_projection_orthographic( scene_camera arg ) -> matrix4_f32
    {
        // Clip Plane Dimensions
        /* Near */  f32 n = arg.near_clip;
        /* Far */   f32 f = arg.far_clip;
        // NOTE: aspect divide doesn't seem to be nessesary
        /* Right */ f32 r = (arg.sensor_size.x / 2.0f);
        /* Left */  f32 l = -r;
        /* Top */   f32 t = (arg.sensor_size.y / 2.0f);
        /* Bottom */f32 b = -t;

        /* This is rearranged for z up, x forward, y right, Unreal/Tachyon coordinates

           NOTE: This used to be X right to make it a bit like screen coordinates,
           but I think that's a bit stupid and using forward-up-right declerations
           is much more user friendly. Additionally it means coordinate versions are
           done in one time constants, not constantly throughout the code.

           NOTE: This is also a Vulkan specific function. It generates a Vulkan
           compatible projection but the coordinate rearrangement to NDC is performed
           later. This does format depth in 0-1.0 however.*/
        return matrix4_f32 {
            1/(f-n),    0.0f,       0.0f,       -n/(f-n),
            0.0f,       2/(r-l),    0.0f,       -(r+l) / (r-l),
            0.0f,       0.0f,       2/(t-b),    -(t+b)/(t-b),
            0.0f,       0.0f,       0.0f,       1.0f
        };
    }

    constexpr
    PROC matrix_projection_perspective( scene_camera arg ) -> matrix4_f32
    {
        f32 camera_width = std::round( arg.sensor_size.x );
        f32 aspect_ratio_vh = arg.sensor_size.y / arg.sensor_size.x;
        // Clip Plane Dimensions
        /* Near */  f32 n = arg.near_clip;
        /* Far */   f32 f = arg.far_clip;
        /* Right */ f32 r = -(camera_width / 2.0f) / aspect_ratio_vh;
        /* Left */  f32 l = -r;
        /* Top */   f32 t = (camera_width / 2.0f);
        /* Bottom */f32 b = -t;

        // TODO: Temporary fix cuz too lazy to transpose algorithm.
        // TODO:. Well... This is for NDC coordinates...
        return matrix4_f32 {
            (2.f*n) / (r-l),       0.f,               0.0f,         0,
            0.f,                   (2.f*n) / (t-b),   0.0f,         0,
            (r+l) / (r-l),         (t+b)/(t-b),    -(f+n)/(f-n),    -1,
            0.f,                   0.f,        -(2.f*f*n)/(f-n),    0
        };
    }

    constexpr
    PROC v3_f32_fru( f32 forward, f32 right, f32 up ) -> v3_f32
    {   return v3_f32{ forward, right, up };
    }

    constexpr
    PROC v2_fru_v3( v2_f32 arg ) -> v3_f32
    {   return v3_f32{ 0.0, arg.x, arg.y };
    }

    constexpr
    PROC v3_f32_luf( f32 left, f32 up, f32 forward ) -> v3_f32
    {
        return v3_f32 { forward, -left, up };
    }

        // Conversion
            // Spherical coordinates
            TYON_CUDA_SHARED
            PROC cartesian_to_spherical(const v3_f32 cartesian) -> v3_f32;

            TYON_CUDA_SHARED
            PROC spherical_to_cartesian(const v3_f32 spherical) -> v3_f32;



        // Utility



    struct mesh_triangle
    {
        array<v3_f32> vertex_list;
        constexpr PROC vertexs() -> i64
        {   ERROR_GUARD( vertex_list.size() % 3 == 0, "One or more triangles are incomplete" );
            return vertex_list.size() / 3;;
        }
    };

    struct mesh_quad
    {
        array<v3_f32> vertex_list;
        constexpr PROC vertexs() -> i64
        {   ERROR_GUARD( vertex_list.size() % 4 == 0, "One or more triangles are incomplete" );
            return vertex_list.size() / 4;;
        };
    };

    struct mesh_triangle_indexed
    {
        array<v3_f32> vertex_list;
        array<v3_f32> indexes;
        constexpr PROC vertexs() -> i64
        {   ERROR_GUARD( vertex_list.size() % 3 == 0, "One or more triangles are incomplete" );
            return vertex_list.size() / 3;;
        }
    };

    inline
    PROC mesh_lines_zy( const array<v3_f32>& points, f32 thickness ) -> mesh_triangle
    {
        mesh_triangle result {};
        ERROR_GUARD( in_range( thickness, 0, 1e6 ), "Line thickness is unreasonable." );
        ERROR_GUARD( in_range( points.size(), 2, 1000000 ), "Number of points is unreasonable");

        // One quad for every point added -1 for the end not being paired, 2
        // triangles, 6 points, duplicated vertices
        i64 vertex_count = (points.size() - 1) * 6;
        result.vertex_list.change_allocation( vertex_count );
        // -1 to stop early because we're using 2 points at a time
        i64 i_limit = (points.size() - 1);
        // Last iterated index
        f32 half_thick = thickness / 2.0f;

        // previous point and current point
        v3_f32 p1 = points[0];
        v3_f32 p2 = points[0 +1];
        // right-left vertexes
        v3_f32 r1, r2, l1, l2;
        // NOTE: Should be an normal orthoganol to the line specifically in the yz plane
        // NOTE: The direction is not important, we will calculate both anyway
        v3_f32 n1 = vector_normalize( { 0.0, p2.z - p1.z, p1.y - p2.y } );
        v3_f32 n2;
        r1 = (n1 * half_thick + points[0]);
        l1 = (-n1 * half_thick + points[0]);
        // SECTION: Create vertexes without triangulation
        for (i64 i=1; i < i_limit; ++i)
        {
            p1 = points[i];
            p2 = points[i +1];
            ERROR_GUARD( near_zero( p1.x, 0.05f ) && near_zero( p2.x, 0.05f ),
                         "Function isn't designed for points moving on the x-axis" );
            constexpr f32 tolerance = 0.05;
            ERROR_GUARD( ! (approximate_identity( p1.y, p2.y, tolerance) &&
                            approximate_identity( p1.z, p2.z, tolerance)),
                         "points is not a valid line" );
            // NOTE: 4 corners of new quad (r and l doesn't mean anything,
            // they're just a position off to the side of the center line
            n2 = vector_normalize( { 0.0, p2.z - p1.z, p1.y - p2.y } );
            // TODO: needs to check for >0.5 turn swings
            auto miter = (n2 + n1) / (1 + vector_dot( n2, n1));
            r2 = (miter * half_thick + p1);
            l2 = (-miter * half_thick + p1);

            // Triangulate
            // First triangle
            result.vertex_list.push_tail( r1 );
            result.vertex_list.push_tail( r2 );
            result.vertex_list.push_tail( l1 );
            // Second triangle
            result.vertex_list.push_tail( l1 );
            result.vertex_list.push_tail( r2 );
            result.vertex_list.push_tail( l2 );
            // Save the orthonormal to the previous one so we can use it for corner blending
            n1 = n2;
            // Save 2 adjoining vertexes too
            r1 = r2;
            l1 = l2;
        }
        // Last quad, give the final points a non-mitered end
        // NOTE: Consider capping the lines
        p1 = points[ points.size() -2];
        p2 = points[ points.size() -1 ];
        n2 = vector_normalize( { 0.0, p2.z - p1.z, p1.y - p2.y } );
        /** If we have a fully enclosed line we can merge the ends and miter them */
        v3_f32 pf1 = points[0];
        v3_f32 pf2 = points[1];
        bool enclosed_line = (approximate_identity( p2.y, pf1.y, 0.05f) &&
                              approximate_identity( p2.z, pf1.z, 0.05f));
        if (enclosed_line)
        {
            v3_f32 nf = vector_normalize( { 0.0, pf2.z - pf1.z, pf1.y - pf2.y } );
            auto miter_f = (nf + n2) / (1 + vector_dot( nf, n2));
            r2 = (miter_f * half_thick + p2);
            l2 = (-miter_f * half_thick + p2);

            // Edit very first triangles to have shared mitered vertexes
            result.vertex_list[0] = r2;
            result.vertex_list[2] = l2;
            result.vertex_list[3] = l2;
        }
        else
        {
            r2 = (p2 + n2 * half_thick);
            l2 = (p2 + -n2 * half_thick);
        }

        result.vertex_list.push_tail( r1 );
        result.vertex_list.push_tail( r2 );
        result.vertex_list.push_tail( l1 );
        // Second triangle
        result.vertex_list.push_tail( l1 );
        result.vertex_list.push_tail( r2 );
        result.vertex_list.push_tail( l2 );
        result.vertex_list.map_procedure( [](v3_f32 arg) {
            fmt::print( "[{} {} {}]", arg.x, arg.y, arg.z ); } );
        ERROR_GUARD( result.vertex_list.size() == vertex_count, "Wrong number of verticies" );
        return result;
    }

    // TODO: Add front face???
    inline
    PROC geometry_rectangle( v2_f32 size ) -> array<v3_f32>
    {
        f32 w = size.x/2;
        f32 h = size.y/2;
        // Counter clockwise
        array<v3_f32> result = {
            { 0.0, -w,  h },
            { 0.0,  w, -h },
            { 0.0,  w,  h },

            { 0.0, -w,  h },
            { 0.0, -w, -h },
            { 0.0,  w, -h },
        };
        return result;
    }

    enum class e_triangulation : i32
    {
        grid,
        fan,
        strip,
        ear_clipping
    };

    inline
    PROC geometry_circle(
        f32 radius, f32 segments, e_triangulation triangulation = e_triangulation::fan )
    -> array<v3_f32>
    {
        ERROR_GUARD( triangulation == e_triangulation::fan, "" );
        array<v3_f32> result;
        f32 angle = 0;
        f32 next_angle = 0;
        f32 segment_arc = (6.283185307 / segments);
        v3_f32 point;
        v3_f32 point2;
        for (i32 i_segment=0; i_segment < segments; ++i_segment)
        {
            // We make points clockwise but wind the triangles anti-clockwise (front-face)
            next_angle += segment_arc;

            point = {
                0.0,                  // Forward axis not used, 2D
                sinf(angle) * radius, // opposite is Up/Down axis
                cosf(angle) * radius // adjacent is Right/Left axis
            };
            point2 = {
                0.0,
                sinf(next_angle) * radius, // opposite is Up/Down axis
                cosf(next_angle) * radius // adjacent is Right/Left axis
            };
            /* We make the first vertex on the outside the first vertex of each
               triangle don't overlap in the middle for debugging convenience */
            result.push_back( point );
            result.push_back( v3_f32{0.0} );
            result.push_back( point2 );

            angle += segment_arc;
        }
        return result;
    }

    inline
    PROC geometry_elipse( f32 major_radius, f32 minor_radius, f32 segments ) -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_cube( f32 width, f32 height = 0, f32 depth = 0 ) -> array<v3_f32>
    {
        // Half width
        f32 w = width/2;
        f32 h = (height ? height/2 : w);
        f32 d = (depth ? depth/2 : w);
        // Counter-Clickwise faces
        array<v3_f32> result = {
            // front top-right tri
            v3_f32_fru( -d, -w, h ),           // 1
            v3_f32_fru( -d,  w, -h ),          // 2
            v3_f32_fru( -d,  w, h ),           // 3
            // front bottom-left tri
            v3_f32_fru( -d,  -w, h ),          // 4
            v3_f32_fru( -d,  -w, -h ),         // 5
            v3_f32_fru( -d,  w, -h ),          // 6
            // left bottom-right
            v3_f32_fru( -d,  -w, h ),          // 7
            v3_f32_fru( d,  -w, -h ),          // 8
            v3_f32_fru( -d,  -w, -h ),         // 9
            // left top-right
            v3_f32_fru( -d,  -w, h ),          // 10
            v3_f32_fru( d,  -w, h ),            // 11
            v3_f32_fru( d,  -w, -h ),           // 12
            // top left-forward
            v3_f32_fru( -d, -w, h ),            // 13
            v3_f32_fru( d, w, h ),              // 14
            v3_f32_fru( d, -w, h ),             // 15
            // top right-backward
            v3_f32_fru( -d,  -w, h ),           // 16
            v3_f32_fru( -d,  w, h ),            // 17
            v3_f32_fru( d,  w, h ),             // 18
            // right top-left
            v3_f32_fru( d,  w, h ),             // 19
            v3_f32_fru( -d,  w, h ),            // 20
            v3_f32_fru( -d,  w, -h ),           // 21
            // right bottom-right
            v3_f32_fru( d,  w, h ),             // 22
            v3_f32_fru( -d,  w, -h ),           // 23
            v3_f32_fru( d,  w, -h ),            // 24
            // back bottom-left
            v3_f32_fru( d,  w, h ),             // 25
            v3_f32_fru( d,  w, -h ),            // 26
            v3_f32_fru( d,  -w, -h ),           // 27
            // back top-right
            v3_f32_fru( d,  w, h ),             // 28
            v3_f32_fru( d, -w, -h ),            // 29
            v3_f32_fru( d, -w, h ),             // 30
            // bottom right-back
            v3_f32_fru( d, -w, -h ),            // 31
            v3_f32_fru( d, w, -h ),             // 32
            v3_f32_fru( -d, w, -h ),            // 33
            // bottom left-forward
            v3_f32_fru( d, -w, -h ),            // 34
            v3_f32_fru( -d, w, -h ),            // 35
            v3_f32_fru( -d, -w, -h ),           // 36
        };
        return result;
    }

    inline
    PROC geometry_sphere( f32 radius ) -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_torus( f32 radius_ring, f32 radius_cross, f32 segments ) -> array<v3_f32>
    {
        return {};
    }


    struct geometry_torus_args
    {
        array<v3_f32> ring_shape;
        f32 radius_ring = 0;
        f32 ring_segments = 0;
        f32 twist = 0 ;
        f32 twist_phase = 0;
    };
    inline
    PROC geometry_torus_generic( geometry_torus_args args ) -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_spine() -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_pipe() -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_extrude_2d( array<v3_f32> geometry ) -> array<v3_f32>
    {
        return {};
    }

    inline
    PROC geometry_extrude_faces( array<v3_f32> geometry, array<i32> target_faces ) -> array<v3_f32>
    {
        return {};
    }

    // TODO: Sphere
    // TODO: Torus
    // TODO: Cylinder
    // TODO: Cone
    // TODO: Cuboid
    // TODO: N Base Pyramid
    // TODO: Triangular Prism
    // TODO: N Prism

    // Center-origin X axis-aligned bounding box
    inline
    PROC geometry_bounding_box_2d( array<v3_f32> arg ) -> box_2d
    {
        box_2d result;
        if (arg.size() == 0) { return result; }
        // Use infinity to capture edge cases where the meshes cross over origin lines
        f32 up = -f32_infinity;
        f32 down = f32_infinity;
        f32 left = f32_infinity;
        f32 right = -f32_infinity;
        // TODO: hardcoded for screen camera coordinates
        v3_f32 a1;
        i64 i_limit = arg.size();
        for (i64 i=0; i < i_limit; ++i)
        {
            a1 = arg[i];
            // Iterate over and find the furthest extents of the mesh
            right = (a1.y > right ? a1.y : right);
            left  = (a1.y < left  ? a1.y : left);
            up    = (a1.z > up    ? a1.z : up);
            down  = (a1.z < down  ? a1.z : down);
        }
        f32 left_right_distance = (left - right);
        f32 up_down_distance = (up - down);
        // NOTE: Whatever you pick make sure you subtract from left argument of the distance calculation
        result.size.x = absolute(left_right_distance);
        result.size.y = absolute(up_down_distance);
        // Simplification of left - (left - right)/2
        result.position.x = (left + right) * 0.5;
        result.position.y = (up + down) * 0.5;
        return result;
    }

    // usng fstring = std::string;;
    constexpr fstring
    format_as( v3_f32 arg )
    { return fmt::format( "[{:.5} {:.5} {:.5}]", arg.x, arg.y, arg.z ); }

    inline fstring
    format_as( v2_f32 arg )
    { return fmt::format( "[{:.5} {:.5}]", arg.x, arg.y ); }

#pragma pack(pop)
}
