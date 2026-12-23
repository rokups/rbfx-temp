// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/Profiler.h"
#include "Urho3D/Graphics/Camera.h"
#include "Urho3D/Graphics/OcclusionBuffer.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/Math/Simd.h"

#include "Urho3D/DebugNew.h"

URHO3D_BEGIN_OPTIMIZED

namespace Urho3D
{

enum ClipMask : unsigned
{
    CLIPMASK_X_POS = 0x1,
    CLIPMASK_X_NEG = 0x2,
    CLIPMASK_Y_POS = 0x4,
    CLIPMASK_Y_NEG = 0x8,
    CLIPMASK_Z_POS = 0x10,
    CLIPMASK_Z_NEG = 0x20,
};
URHO3D_FLAGSET(ClipMask, ClipMaskFlags);

/// Size of a block in pixels. Each block has one bit per pixel in a 32-bit mask.
static const int BLOCK_WIDTH = 8;
static const int BLOCK_HEIGHT = 4;
/// The rasterizer works on a tile of 4x1 blocks at a time, or 4x2 blocks if there are 256-bit vectors.
/// A vector has one lane for each row of pixels, or one lane for each block.
#if HWY_MAX_BYTES >= 32
static const int TILE_LANES = 8;
#else
static const int TILE_LANES = 4;
#endif
static const int TILE_WIDTH = 4 * BLOCK_WIDTH;
static const int TILE_HEIGHT = TILE_LANES;

OcclusionBuffer::OcclusionBuffer(Context* context) :
    Object(context)
{
}

OcclusionBuffer::~OcclusionBuffer() = default;

void OcclusionBuffer::RegisterObject(Context* context)
{
    context->AddFactoryReflection<OcclusionBuffer>();
}

bool OcclusionBuffer::SetSize(int width, int height)
{
    // Force the height to full blocks. The coordinates are relative, so this only changes the size of a pixel.
    height = (height + BLOCK_HEIGHT - 1) / BLOCK_HEIGHT * BLOCK_HEIGHT;

    if (width == width_ && height == height_)
        return true;

    if (width <= 0 || height <= 0)
        return false;

    if (!IsPowerOfTwo((unsigned)width))
    {
        URHO3D_LOGERRORF("Requested occlusion buffer width %d is not a power of two", width);
        return false;
    }

    width_ = width;
    height_ = height;

    // Whole tiles in both directions, and one more vector at the end, because the visibility test can read past the last block
    stride_ = (width + TILE_WIDTH - 1) / TILE_WIDTH * 4;
    const unsigned numBlocks = stride_ * ((height + TILE_HEIGHT - 1) / TILE_HEIGHT * TILE_HEIGHT / BLOCK_HEIGHT) + 4;
    referenceDepth_.resize(numBlocks);
    workingDepth_.resize(numBlocks);
    workingMask_.resize(numBlocks);
    Clear();

    URHO3D_LOGDEBUG("Set occlusion buffer size " + ea::to_string(width_) + "x" + ea::to_string(height_));

    CalculateViewport();
    return true;
}

void OcclusionBuffer::SetView(Camera* camera)
{
    if (!camera)
        return;

    view_ = camera->GetView();
    projection_ = camera->GetProjection();

    // Replace Z by W - Z: 1 at the near plane and 0 at the far plane after the division by W.
    // This is linear on the screen for all cameras, and floats are more precise close to 0, where the distant objects are.
    Matrix4 projection = projection_;
    projection.m20_ = projection_.m30_ - projection_.m20_;
    projection.m21_ = projection_.m31_ - projection_.m21_;
    projection.m22_ = projection_.m32_ - projection_.m22_;
    projection.m23_ = projection_.m33_ - projection_.m23_;
    viewProj_ = projection * view_;

    nearClip_ = camera->GetNearClip();
    farClip_ = camera->GetFarClip();
    reverseCulling_ = camera->GetReverseCulling();
    CalculateViewport();
}

void OcclusionBuffer::SetMaxTriangles(unsigned triangles)
{
    maxTriangles_ = triangles;
}

void OcclusionBuffer::SetCullMode(CullMode mode)
{
    if (reverseCulling_)
    {
        if (mode == CULL_CW)
            mode = CULL_CCW;
        else if (mode == CULL_CCW)
            mode = CULL_CW;
    }
    cullMode_ = mode;
}

void OcclusionBuffer::Reset()
{
    numTriangles_ = 0;
    batches_.clear();
}

void OcclusionBuffer::Clear()
{
    Reset();

    ea::fill(referenceDepth_.begin(), referenceDepth_.end(), 0.0f);
    ea::fill(workingDepth_.begin(), workingDepth_.end(), 0.0f);
    ea::fill(workingMask_.begin(), workingMask_.end(), 0u);
}

bool OcclusionBuffer::AddTriangles(const Matrix3x4& model, const void* vertexData, unsigned vertexSize, unsigned vertexStart,
    unsigned vertexCount)
{
    batches_.resize(batches_.size() + 1);
    OcclusionBatch& batch = batches_.back();

    batch.model_ = model;
    batch.vertexData_ = vertexData;
    batch.vertexSize_ = vertexSize;
    batch.indexData_ = nullptr;
    batch.indexSize_ = 0;
    batch.drawStart_ = vertexStart;
    batch.drawCount_ = vertexCount;

    numTriangles_ += vertexCount / 3;
    return numTriangles_ <= maxTriangles_;
}

bool OcclusionBuffer::AddTriangles(const Matrix3x4& model, const void* vertexData, unsigned vertexSize, const void* indexData,
    unsigned indexSize, unsigned indexStart, unsigned indexCount)
{
    batches_.resize(batches_.size() + 1);
    OcclusionBatch& batch = batches_.back();

    batch.model_ = model;
    batch.vertexData_ = vertexData;
    batch.vertexSize_ = vertexSize;
    batch.indexData_ = indexData;
    batch.indexSize_ = indexSize;
    batch.drawStart_ = indexStart;
    batch.drawCount_ = indexCount;

    numTriangles_ += indexCount / 3;
    return numTriangles_ <= maxTriangles_;
}

void OcclusionBuffer::DrawTriangles()
{
    URHO3D_PROFILE("DrawOcclusionBatchWork");

    if (!referenceDepth_.empty())
    {
        for (const OcclusionBatch& batch : batches_)
            DrawBatch(batch);
    }
    batches_.clear();
}

void OcclusionBuffer::ResetUseTimer()
{
    useTimer_.Reset();
}

bool OcclusionBuffer::IsVisible(const BoundingBox& worldSpaceBox) const
{
    if (referenceDepth_.empty())
        return true;

    using namespace Simd;
    const auto d = Float4Tag;
    const Vector3& boxMin = worldSpaceBox.min_;
    const Vector3& boxMax = worldSpaceBox.max_;

    // Transform the corners. Each vector has the 4 corners of one Z side of the box
    const Float4 x = hn::Dup128VecFromValues(d, boxMin.x_, boxMax.x_, boxMin.x_, boxMax.x_);
    const Float4 y = hn::Dup128VecFromValues(d, boxMin.y_, boxMin.y_, boxMax.y_, boxMax.y_);
    const Float4 z0 = hn::Set(d, boxMin.z_);
    const Float4 z1 = hn::Set(d, boxMax.z_);
    const auto transformRow = [&](float mx, float my, float mz, float mw, Float4& row0, Float4& row1)
    {
        const Float4 xyw = hn::MulAdd(hn::Set(d, mx), x, hn::MulAdd(hn::Set(d, my), y, hn::Set(d, mw)));
        row0 = hn::MulAdd(hn::Set(d, mz), z0, xyw);
        row1 = hn::MulAdd(hn::Set(d, mz), z1, xyw);
    };

    // Move the box closer by a small bias. If any of the corners cross the near plane, assume visible
    Float4 clipZ0, clipZ1, clipW0, clipW1;
    transformRow(viewProj_.m20_, viewProj_.m21_, viewProj_.m22_, viewProj_.m23_, clipZ0, clipZ1);
    transformRow(viewProj_.m30_, viewProj_.m31_, viewProj_.m32_, viewProj_.m33_, clipW0, clipW1);
    const Float4 bias = hn::Set(d, OCCLUSION_RELATIVE_BIAS);
    clipZ0 = hn::Add(clipZ0, bias);
    clipZ1 = hn::Add(clipZ1, bias);
    if (!hn::AllTrue(d, hn::And(hn::Lt(clipZ0, clipW0), hn::Lt(clipZ1, clipW1))))
        return true;

    // Transform to screen space
    Float4 clipX0, clipX1, clipY0, clipY1;
    transformRow(viewProj_.m00_, viewProj_.m01_, viewProj_.m02_, viewProj_.m03_, clipX0, clipX1);
    transformRow(viewProj_.m10_, viewProj_.m11_, viewProj_.m12_, viewProj_.m13_, clipY0, clipY1);
    const Float4 invW0 = hn::Div(hn::Set(d, 1.0f), clipW0);
    const Float4 invW1 = hn::Div(hn::Set(d, 1.0f), clipW1);

    // Expand the rect 1 pixel in each direction, because a pixel is covered if only its center is covered.
    // Limit the coordinates to a range that fits into an integer
    const auto project = [&](const Float4& clip0, const Float4& clip1, float scale, float offset, int size, int& first, int& last)
    {
        const Float4 s = hn::Set(d, scale);
        const Float4 o = hn::Set(d, offset);
        const Float4 p0 = hn::MulAdd(hn::Mul(invW0, clip0), s, o);
        const Float4 p1 = hn::MulAdd(hn::Mul(invW1, clip1), s, o);
        first = FloorToInt(Clamp(hn::ReduceMin(d, hn::Min(p0, p1)) - 1.0f, 0.0f, size + 1.0f));
        last = FloorToInt(Clamp(hn::ReduceMax(d, hn::Max(p0, p1)) + 1.0f, -1.0f, size - 1.0f));
    };
    int left, right, top, bottom;
    project(clipX0, clipX1, scaleX_, offsetX_, width_, left, right);
    project(clipY0, clipY1, scaleY_, offsetY_, height_, top, bottom);

    // If the rect is outside, let frustum culling handle
    if (left > right || top > bottom)
        return true;

    // The box is hidden if its nearest depth is behind the farthest depth of each block
    const Float4 nearest = hn::Max(hn::Max(hn::Mul(invW0, clipZ0), hn::Mul(invW1, clipZ1)), hn::Zero(d));
    const Float4 depth = hn::Set(d, hn::ReduceMax(d, nearest));
    const int firstColumn = left / BLOCK_WIDTH;
    const int numColumns = right / BLOCK_WIDTH - firstColumn + 1;
    const auto lastMask = hn::FirstN(d, (numColumns - 1) % 4 + 1);
    for (int row = top / BLOCK_HEIGHT; row <= bottom / BLOCK_HEIGHT; ++row)
    {
        const float* src = &referenceDepth_[row * stride_ + firstColumn];
        int column = 0;
        for (; column + 4 < numColumns; column += 4)
        {
            if (!hn::AllFalse(d, hn::Ge(depth, hn::LoadU(d, src + column))))
                return true;
        }
        if (!hn::AllFalse(d, hn::And(lastMask, hn::Ge(depth, hn::LoadU(d, src + column)))))
            return true;
    }

    return false;
}

unsigned OcclusionBuffer::GetUseTimer()
{
    return useTimer_.GetMSec(false);
}


void OcclusionBuffer::DrawBatch(const OcclusionBatch& batch)
{
    Matrix4 modelViewProj = viewProj_ * batch.model_;

    // Theoretical max. amount of vertices if each of the 6 clipping planes doubles the triangle count
    Vector4 vertices[64 * 3];

    if (!batch.indexData_)
    {
        const unsigned char* srcData = ((const unsigned char*)batch.vertexData_) + batch.drawStart_ * batch.vertexSize_;

        unsigned index = 0;
        while (index + 2 < batch.drawCount_)
        {
            const Vector3& v0 = *((const Vector3*)(&srcData[index * batch.vertexSize_]));
            const Vector3& v1 = *((const Vector3*)(&srcData[(index + 1) * batch.vertexSize_]));
            const Vector3& v2 = *((const Vector3*)(&srcData[(index + 2) * batch.vertexSize_]));

            vertices[0] = ModelTransform(modelViewProj, v0);
            vertices[1] = ModelTransform(modelViewProj, v1);
            vertices[2] = ModelTransform(modelViewProj, v2);
            DrawTriangle(vertices);

            index += 3;
        }
    }
    else
    {
        const auto* srcData = (const unsigned char*)batch.vertexData_;

        // 16-bit indices
        if (batch.indexSize_ == sizeof(unsigned short))
        {
            const unsigned short* indices = ((const unsigned short*)batch.indexData_) + batch.drawStart_;
            const unsigned short* indicesEnd = indices + batch.drawCount_;

            while (indices < indicesEnd)
            {
                const Vector3& v0 = *((const Vector3*)(&srcData[indices[0] * batch.vertexSize_]));
                const Vector3& v1 = *((const Vector3*)(&srcData[indices[1] * batch.vertexSize_]));
                const Vector3& v2 = *((const Vector3*)(&srcData[indices[2] * batch.vertexSize_]));

                vertices[0] = ModelTransform(modelViewProj, v0);
                vertices[1] = ModelTransform(modelViewProj, v1);
                vertices[2] = ModelTransform(modelViewProj, v2);
                DrawTriangle(vertices);

                indices += 3;
            }
        }
        else
        {
            const unsigned* indices = ((const unsigned*)batch.indexData_) + batch.drawStart_;
            const unsigned* indicesEnd = indices + batch.drawCount_;

            while (indices < indicesEnd)
            {
                const Vector3& v0 = *((const Vector3*)(&srcData[indices[0] * batch.vertexSize_]));
                const Vector3& v1 = *((const Vector3*)(&srcData[indices[1] * batch.vertexSize_]));
                const Vector3& v2 = *((const Vector3*)(&srcData[indices[2] * batch.vertexSize_]));

                vertices[0] = ModelTransform(modelViewProj, v0);
                vertices[1] = ModelTransform(modelViewProj, v1);
                vertices[2] = ModelTransform(modelViewProj, v2);
                DrawTriangle(vertices);

                indices += 3;
            }
        }
    }
}

inline Vector4 OcclusionBuffer::ModelTransform(const Matrix4& transform, const Vector3& vertex) const
{
    return Vector4(
        transform.m00_ * vertex.x_ + transform.m01_ * vertex.y_ + transform.m02_ * vertex.z_ + transform.m03_,
        transform.m10_ * vertex.x_ + transform.m11_ * vertex.y_ + transform.m12_ * vertex.z_ + transform.m13_,
        transform.m20_ * vertex.x_ + transform.m21_ * vertex.y_ + transform.m22_ * vertex.z_ + transform.m23_,
        transform.m30_ * vertex.x_ + transform.m31_ * vertex.y_ + transform.m32_ * vertex.z_ + transform.m33_
    );
}

inline Vector3 OcclusionBuffer::ViewportTransform(const Vector4& vertex) const
{
    float invW = 1.0f / vertex.w_;
    return Vector3(
        invW * vertex.x_ * scaleX_ + offsetX_,
        invW * vertex.y_ * scaleY_ + offsetY_,
        invW * vertex.z_
    );
}

inline Vector4 OcclusionBuffer::ClipEdge(const Vector4& v0, const Vector4& v1, float d0, float d1) const
{
    float t = d0 / (d0 - d1);
    return v0 + t * (v1 - v0);
}

inline float OcclusionBuffer::SignedArea(const Vector3& v0, const Vector3& v1, const Vector3& v2) const
{
    float aX = v0.x_ - v1.x_;
    float aY = v0.y_ - v1.y_;
    float bX = v2.x_ - v1.x_;
    float bY = v2.y_ - v1.y_;
    return aX * bY - aY * bX;
}

void OcclusionBuffer::CalculateViewport()
{
    scaleX_ = 0.5f * width_;
    scaleY_ = -0.5f * height_;
    offsetX_ = 0.5f * width_;
    offsetY_ = 0.5f * height_;
    projOffsetScaleX_ = projection_.m00_ * scaleX_;
    projOffsetScaleY_ = projection_.m11_ * scaleY_;
}

void OcclusionBuffer::DrawTriangle(Vector4* vertices)
{
    ClipMaskFlags clipMask{};
    ClipMaskFlags andClipMask{};
    bool drawOk = false;
    Vector3 projected[3];

    // Build the clip plane mask for the triangle
    for (unsigned i = 0; i < 3; ++i)
    {
        ClipMaskFlags vertexClipMask{};

        if (vertices[i].x_ > vertices[i].w_)
            vertexClipMask |= CLIPMASK_X_POS;
        if (vertices[i].x_ < -vertices[i].w_)
            vertexClipMask |= CLIPMASK_X_NEG;
        if (vertices[i].y_ > vertices[i].w_)
            vertexClipMask |= CLIPMASK_Y_POS;
        if (vertices[i].y_ < -vertices[i].w_)
            vertexClipMask |= CLIPMASK_Y_NEG;
        if (vertices[i].z_ > vertices[i].w_)
            vertexClipMask |= CLIPMASK_Z_POS;
        if (vertices[i].z_ < 0.0f)
            vertexClipMask |= CLIPMASK_Z_NEG;

        clipMask |= vertexClipMask;

        if (!i)
            andClipMask = vertexClipMask;
        else
            andClipMask &= vertexClipMask;
    }

    // If triangle is fully behind any clip plane, can reject quickly
    if (andClipMask)
        return;

    // Check if triangle is fully inside
    if (!clipMask)
    {
        projected[0] = ViewportTransform(vertices[0]);
        projected[1] = ViewportTransform(vertices[1]);
        projected[2] = ViewportTransform(vertices[2]);

        bool clockwise = SignedArea(projected[0], projected[1], projected[2]) < 0.0f;
        if (cullMode_ == CULL_NONE || (cullMode_ == CULL_CCW && clockwise) || (cullMode_ == CULL_CW && !clockwise))
        {
            DrawTriangle2D(projected);
            drawOk = true;
        }
    }
    else
    {
        bool triangles[64];

        // Initial triangle
        triangles[0] = true;
        unsigned numTriangles = 1;

        if (clipMask & CLIPMASK_X_POS)
            ClipVertices(Vector4(-1.0f, 0.0f, 0.0f, 1.0f), vertices, triangles, numTriangles);
        if (clipMask & CLIPMASK_X_NEG)
            ClipVertices(Vector4(1.0f, 0.0f, 0.0f, 1.0f), vertices, triangles, numTriangles);
        if (clipMask & CLIPMASK_Y_POS)
            ClipVertices(Vector4(0.0f, -1.0f, 0.0f, 1.0f), vertices, triangles, numTriangles);
        if (clipMask & CLIPMASK_Y_NEG)
            ClipVertices(Vector4(0.0f, 1.0f, 0.0f, 1.0f), vertices, triangles, numTriangles);
        if (clipMask & CLIPMASK_Z_POS)
            ClipVertices(Vector4(0.0f, 0.0f, -1.0f, 1.0f), vertices, triangles, numTriangles);
        if (clipMask & CLIPMASK_Z_NEG)
            ClipVertices(Vector4(0.0f, 0.0f, 1.0f, 0.0f), vertices, triangles, numTriangles);

        // Draw each accepted triangle
        for (unsigned i = 0; i < numTriangles; ++i)
        {
            if (triangles[i])
            {
                unsigned index = i * 3;
                projected[0] = ViewportTransform(vertices[index]);
                projected[1] = ViewportTransform(vertices[index + 1]);
                projected[2] = ViewportTransform(vertices[index + 2]);

                bool clockwise = SignedArea(projected[0], projected[1], projected[2]) < 0.0f;
                if (cullMode_ == CULL_NONE || (cullMode_ == CULL_CCW && clockwise) || (cullMode_ == CULL_CW && !clockwise))
                {
                    DrawTriangle2D(projected);
                    drawOk = true;
                }
            }
        }
    }

    if (drawOk)
        ++numTriangles_;
}

void OcclusionBuffer::ClipVertices(const Vector4& plane, Vector4* vertices, bool* triangles, unsigned& numTriangles)
{
    unsigned num = numTriangles;

    for (unsigned i = 0; i < num; ++i)
    {
        if (triangles[i])
        {
            unsigned index = i * 3;
            float d0 = plane.DotProduct(vertices[index]);
            float d1 = plane.DotProduct(vertices[index + 1]);
            float d2 = plane.DotProduct(vertices[index + 2]);

            // If all vertices behind the plane, reject triangle
            if (d0 < 0.0f && d1 < 0.0f && d2 < 0.0f)
            {
                triangles[i] = false;
                continue;
            }
            // If 2 vertices behind the plane, create a new triangle in-place
            else if (d0 < 0.0f && d1 < 0.0f)
            {
                vertices[index] = ClipEdge(vertices[index], vertices[index + 2], d0, d2);
                vertices[index + 1] = ClipEdge(vertices[index + 1], vertices[index + 2], d1, d2);
            }
            else if (d0 < 0.0f && d2 < 0.0f)
            {
                vertices[index] = ClipEdge(vertices[index], vertices[index + 1], d0, d1);
                vertices[index + 2] = ClipEdge(vertices[index + 2], vertices[index + 1], d2, d1);
            }
            else if (d1 < 0.0f && d2 < 0.0f)
            {
                vertices[index + 1] = ClipEdge(vertices[index + 1], vertices[index], d1, d0);
                vertices[index + 2] = ClipEdge(vertices[index + 2], vertices[index], d2, d0);
            }
            // 1 vertex behind the plane: create one new triangle, and modify one in-place
            else if (d0 < 0.0f)
            {
                unsigned newIdx = numTriangles * 3;
                triangles[numTriangles] = true;
                ++numTriangles;

                vertices[newIdx] = ClipEdge(vertices[index], vertices[index + 2], d0, d2);
                vertices[newIdx + 1] = vertices[index] = ClipEdge(vertices[index], vertices[index + 1], d0, d1);
                vertices[newIdx + 2] = vertices[index + 2];
            }
            else if (d1 < 0.0f)
            {
                unsigned newIdx = numTriangles * 3;
                triangles[numTriangles] = true;
                ++numTriangles;

                vertices[newIdx + 1] = ClipEdge(vertices[index + 1], vertices[index], d1, d0);
                vertices[newIdx + 2] = vertices[index + 1] = ClipEdge(vertices[index + 1], vertices[index + 2], d1, d2);
                vertices[newIdx] = vertices[index];
            }
            else if (d2 < 0.0f)
            {
                unsigned newIdx = numTriangles * 3;
                triangles[numTriangles] = true;
                ++numTriangles;

                vertices[newIdx + 2] = ClipEdge(vertices[index + 2], vertices[index + 1], d2, d1);
                vertices[newIdx] = vertices[index + 2] = ClipEdge(vertices[index + 2], vertices[index], d2, d0);
                vertices[newIdx + 1] = vertices[index + 1];
            }
        }
    }
}

// The rasterizer is based on "Masked Software Occlusion Culling" by Hasselgren, Andersson and Akenine-Moller, 2016.
// Each block of pixels has two layers. The reference layer covers the full block, and only its farthest depth is stored.
// The working layer collects triangles in front of it. When its mask is full, it becomes the new reference layer.

void OcclusionBuffer::DrawTriangle2D(const Vector3* vertices)
{
    using namespace Simd;
    const hn::FixedTag<float, TILE_LANES> df;
    const hn::FixedTag<int32_t, TILE_LANES> di;
    const hn::FixedTag<uint32_t, TILE_LANES> du;
    const hn::FixedTag<int16_t, 2 * TILE_LANES> dh;
    const hn::FixedTag<uint8_t, 4 * TILE_LANES> db;
    using FloatVec = hn::Vec<decltype(df)>;

    const Vector3& v0 = vertices[0];
    const Vector3 e1 = vertices[1] - v0;
    const Vector3 e2 = vertices[2] - v0;
    const float area = e1.x_ * e2.y_ - e2.x_ * e1.y_;
    if (!(Abs(area) > 0.0f))
        return;

    // A row or a column of pixels is covered if its center is covered
    const float minY = Min(Min(vertices[0].y_, vertices[1].y_), vertices[2].y_);
    const float maxY = Max(Max(vertices[0].y_, vertices[1].y_), vertices[2].y_);
    const int firstRow = static_cast<int>(Max(minY, 0.0f) + 0.5f);
    const int endRow = static_cast<int>(Min(maxY, static_cast<float>(height_)) + 0.5f);
    if (firstRow >= endRow)
        return;

    // Depth plane, with the farthest depth inside of a block at the position of its first pixel
    const float farthest = Min(Min(vertices[0].z_, vertices[1].z_), vertices[2].z_);
    const float nearest = Max(Max(vertices[0].z_, vertices[1].z_), vertices[2].z_);
    const float size = Max(Max(Abs(e1.x_), Abs(e2.x_)), maxY - minY);
    float stepX = 0.0f;
    float stepY = 0.0f;
    float origin = farthest;
    // A triangle thinner than one pixel has no usable gradient: use the farthest depth for all pixels
    if (Abs(area) > size)
    {
        stepX = (e1.z_ * e2.y_ - e2.z_ * e1.y_) / area;
        stepY = (e1.x_ * e2.z_ - e2.x_ * e1.z_) / area;
        // The last part is the limit of the rounding errors: a depth that is too near hides visible objects
        origin = v0.z_ - stepX * v0.x_ - stepY * v0.y_ + Min(stepX * BLOCK_WIDTH, 0.0f) + Min(stepY * BLOCK_HEIGHT, 0.0f)
            - 0.001f * (Abs(stepX) + Abs(stepY)) - 0.000001f * nearest;
    }

    // The triangle is between one or two left edges and one or two right edges
    struct Edge
    {
        FloatVec x_, y_, slope_;
    };
    const FloatVec zero = hn::Zero(df);
    const FloatVec limit = hn::Set(df, static_cast<float>(width_));
    Edge left[2] = {{zero, zero, zero}, {zero, zero, zero}};
    Edge right[2] = {{limit, zero, zero}, {limit, zero, zero}};
    unsigned numLeft = 0;
    unsigned numRight = 0;
    for (unsigned i = 0; i < 3; ++i)
    {
        const Vector3& a = vertices[i];
        const Vector3& b = vertices[(i + 1) % 3];
        if (a.y_ == b.y_)
            continue;
        // Start from the upper vertex, so two triangles get the same result for a common edge
        const bool isDown = a.y_ < b.y_;
        const Vector3& upper = isDown ? a : b;
        const Vector3& lower = isDown ? b : a;
        const float slope = Clamp((lower.x_ - upper.x_) / (lower.y_ - upper.y_), -1e9f, 1e9f);
        (isDown == (area > 0.0f) ? right[numRight++] : left[numLeft++]) =
            Edge{hn::Set(df, upper.x_), hn::Set(df, upper.y_), hn::Set(df, slope)};
    }

    const auto rowOffsets = hn::Iota(df, 0.5f);
    const auto blockRows = hn::ConvertTo(df, hn::And(hn::Iota(di, 0), hn::Set(di, BLOCK_HEIGHT)));
    const auto blockOffsets = hn::Dup128VecFromValues(df, 0.0f, 1.0f * BLOCK_WIDTH, 2.0f * BLOCK_WIDTH, 3.0f * BLOCK_WIDTH);
    const auto beginOfByte = hn::Dup128VecFromValues(db, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3);
    const auto endOfByte = hn::Dup128VecFromValues(db, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7, 4, 5, 6, 7);
    const auto blockOfByte = hn::Dup128VecFromValues(db, 0, 0, 0, 0, 8, 8, 8, 8, 16, 16, 16, 16, 24, 24, 24, 24);
    const auto bitsOfColumn = hn::Dup128VecFromValues(db, 0, 1, 3, 7, 15, 31, 63, 127, 255, 0, 0, 0, 0, 0, 0, 0);
    const auto ones = hn::Set(du, 0xffffffffu);
    const FloatVec stepXs = hn::Set(df, stepX);
    const FloatVec farthests = hn::Set(df, farthest);
    const auto edgeX = [&](const Edge& edge, const FloatVec& y)
    {
        return hn::MulAdd(edge.slope_, hn::Sub(y, edge.y_), edge.x_);
    };

    // The two rows of blocks in a 256-bit vector are not adjacent in memory
    [[maybe_unused]] const int stride = stride_;
    const auto load = [&](auto d, const auto* src)
    {
#if HWY_MAX_BYTES >= 32
        const hn::Half<decltype(d)> half;
        return hn::Combine(d, hn::LoadU(half, src + stride), hn::LoadU(half, src));
#else
        return hn::LoadU(d, src);
#endif
    };
    const auto store = [&](const auto& value, auto d, auto* dest)
    {
#if HWY_MAX_BYTES >= 32
        const hn::Half<decltype(d)> half;
        hn::StoreU(hn::LowerHalf(half, value), half, dest);
        hn::StoreU(hn::UpperHalf(half, value), half, dest + stride);
#else
        hn::StoreU(value, d, dest);
#endif
    };

    for (int y = firstRow / TILE_HEIGHT * TILE_HEIGHT; y < endRow; y += TILE_HEIGHT)
    {
        // Covered columns [begin, end) of each row
        const FloatVec centers = hn::Add(hn::Set(df, static_cast<float>(y)), rowOffsets);
        const FloatVec half = hn::Set(df, 0.5f);
        FloatVec leftX = edgeX(left[0], centers);
        FloatVec rightX = edgeX(right[0], centers);
        if (numLeft > 1)
            leftX = hn::Max(leftX, edgeX(left[1], centers));
        else
            rightX = hn::Min(rightX, edgeX(right[1], centers));
        leftX = hn::Min(hn::Max(leftX, zero), limit);
        rightX = hn::Max(hn::Min(rightX, limit), zero);
        auto begin = hn::ConvertTo(di, hn::Add(leftX, half));
        auto end = hn::ConvertTo(di, hn::Add(rightX, half));
        if (y < firstRow || y + TILE_HEIGHT > endRow)
        {
            const auto row = hn::Iota(di, y);
            const auto outside = hn::Or(hn::Lt(row, hn::Set(di, firstRow)), hn::Ge(row, hn::Set(di, endRow)));
            begin = hn::IfThenElse(outside, hn::Set(di, width_), begin);
            end = hn::IfThenZeroElse(outside, end);
        }

        const int beginColumn = hn::ReduceMin(di, begin);
        const int endColumn = hn::ReduceMax(di, end);
        const FloatVec rowDepth = hn::MulAdd(hn::Set(df, stepY), blockRows, hn::Set(df, origin + stepY * y));
        const unsigned rowIndex = y / BLOCK_HEIGHT * stride_;
        float* references = &referenceDepth_[rowIndex];
        float* workings = &workingDepth_[rowIndex];
        unsigned* masks = &workingMask_[rowIndex];
        for (int x = beginColumn / TILE_WIDTH * TILE_WIDTH; x < endColumn; x += TILE_WIDTH)
        {
            const FloatVec column = hn::Add(hn::Set(df, static_cast<float>(x)), blockOffsets);
            const FloatVec depth = hn::Max(hn::MulAdd(stepXs, column, rowDepth), farthests);
            const FloatVec reference = load(df, references + x / BLOCK_WIDTH);
            const auto mask = load(du, masks + x / BLOCK_WIDTH);

            // Covered pixels [begin, end) of each row relative to the tile, saturated to bytes. Each 128 bits: 4 times begin, 4 times end
            const auto tileX = hn::Set(di, x);
#if HWY_MAX_BYTES >= 32
            // The same in each half: this does not move data between the halves
            const auto range16 = hn::ReorderDemote2To(dh, hn::Sub(begin, tileX), hn::Sub(end, tileX));
            const auto range = hn::ReorderDemote2To(db, range16, range16);
#else
            const auto range16 = hn::OrderedDemote2To(dh, hn::Sub(begin, tileX), hn::Sub(end, tileX));
            const auto range = hn::OrderedDemote2To(db, range16, range16);
#endif
            // The 4 bytes of a lane are the 4 rows of a block. Each byte is a mask of the pixels before the given column
            const auto bitsBefore = [&](const hn::Vec<decltype(db)>& rowOfByte)
            {
                const auto column = hn::SaturatedSub(hn::TableLookupBytes(range, rowOfByte), blockOfByte);
                return hn::TableLookupBytes(bitsOfColumn, hn::Min(column, hn::Set(db, static_cast<uint8_t>(BLOCK_WIDTH))));
            };
            const auto coverage = hn::BitCast(du, hn::AndNot(bitsBefore(beginOfByte), bitsBefore(endOfByte)));
            const auto isUsed = hn::And(hn::Gt(depth, reference), hn::RebindMask(df, hn::Ne(coverage, hn::Zero(du))));

            // Start a new working layer if the triangle is much closer, else the old layer limits the depth
            const FloatVec working = load(df, workings + x / BLOCK_WIDTH);
            const auto isEmptyOrReplaced = hn::Or(hn::Eq(mask, hn::Zero(du)), hn::Eq(coverage, ones));
            const auto isCloser = hn::Gt(hn::Sub(depth, working), hn::Sub(working, reference));
            const auto isNew = hn::Or(hn::RebindMask(df, isEmptyOrReplaced), isCloser);
            const FloatVec newDepth = hn::IfThenElse(isNew, depth, hn::Min(working, depth));
            const auto newMask = hn::Or(coverage, hn::IfThenZeroElse(hn::RebindMask(du, isNew), mask));
            const auto isFull = hn::Eq(newMask, ones);

            const FloatVec newReference = hn::IfThenElse(hn::RebindMask(df, isFull), newDepth, reference);
            const auto isUsedMask = hn::RebindMask(du, isUsed);
            store(hn::IfThenElse(isUsed, newReference, reference), df, references + x / BLOCK_WIDTH);
            store(hn::IfThenElse(isUsed, newDepth, working), df, workings + x / BLOCK_WIDTH);
            store(hn::IfThenElse(isUsedMask, hn::IfThenZeroElse(isFull, newMask), mask), du, masks + x / BLOCK_WIDTH);
        }
    }
}

}

URHO3D_END_OPTIMIZED
