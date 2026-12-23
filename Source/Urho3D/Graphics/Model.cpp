// Copyright (c) 2008-2022 the Urho3D project.
// Copyright (c) 2022-2026 the rbfx project.
// This work is licensed under the terms of the MIT license.
// For a copy, see <https://opensource.org/licenses/MIT> or the accompanying LICENSE file.

#include "Urho3D/Precompiled.h"

#include "Urho3D/Core/Context.h"
#include "Urho3D/Core/Profiler.h"
#include "Urho3D/Graphics/Geometry.h"
#include "Urho3D/Graphics/IndexBuffer.h"
#include "Urho3D/Graphics/Model.h"
#include "Urho3D/Graphics/Graphics.h"
#include "Urho3D/Graphics/VertexBuffer.h"
#include "Urho3D/IO/Log.h"
#include "Urho3D/IO/File.h"
#include "Urho3D/IO/FileSystem.h"
#include "Urho3D/IO/VirtualFileSystem.h"
#include "Urho3D/Resource/ResourceCache.h"
#include "Urho3D/Resource/XMLFile.h"

#include "Urho3D/DebugNew.h"

namespace Urho3D
{

namespace
{

/// Find the index of the buffer used by a geometry. Return false if the saved file would not describe the geometry.
/// An absent buffer is allowed only for an empty geometry, which refers to the first buffer.
template <class T>
bool LookupBuffer(unsigned& index, const T* buffer, const ea::vector<SharedPtr<T>>& buffers, bool isEmptyGeometry)
{
    const auto iter = ea::find(buffers.begin(), buffers.end(), buffer);
    index = iter != buffers.end() ? static_cast<unsigned>(iter - buffers.begin()) : 0;
    return buffer ? iter != buffers.end() : isEmptyGeometry && !buffers.empty();
}

} // namespace

Model::Model(Context* context) :
    ResourceWithMetadata(context)
{
}

Model::~Model() = default;

void Model::RegisterObject(Context* context)
{
    context->AddFactoryReflection<Model>();
}

bool Model::BeginLoad(Deserializer& source)
{
    // Check ID
    ea::string fileID = source.ReadFileID();
    if (fileID != "UMDL" && fileID != "UMD2" && fileID != "UMD3")
    {
        URHO3D_LOGERROR(source.GetName() + " is not a valid model file");
        return false;
    }

    // Read version
    const unsigned version = fileID == "UMD3" ? source.ReadUInt() : legacyVersion;
    const bool hasVertexDeclarations = (fileID != "UMDL");

    geometries_.clear();
    geometryBoneMappings_.clear();
    geometryCenters_.clear();
    morphs_.clear();
    vertexBuffers_.clear();
    indexBuffers_.clear();

    unsigned memoryUse = sizeof(Model);
    bool async = GetAsyncLoadState() == ASYNC_LOADING;

    // Counts come from the file, so each of them must fit into the rest of the file
    const auto fitsIntoFile = [&](unsigned long long count, unsigned elementSize)
    { return count * elementSize <= source.GetSize() - source.GetPosition(); };
    const auto fail = [&]()
    {
        URHO3D_LOGERROR(source.GetName() + " is a damaged model file");
        return false;
    };

    // Read vertex buffers
    unsigned numVertexBuffers = source.ReadUInt();
    if (!fitsIntoFile(numVertexBuffers, 4 * sizeof(unsigned)))
        return fail();
    vertexBuffers_.reserve(numVertexBuffers);
    morphRangeStarts_.resize(numVertexBuffers);
    morphRangeCounts_.resize(numVertexBuffers);
    loadVBData_.resize(numVertexBuffers);
    for (unsigned i = 0; i < numVertexBuffers; ++i)
    {
        VertexBufferDesc& desc = loadVBData_[i];

        desc.vertexCount_ = source.ReadUInt();
        if (!hasVertexDeclarations)
        {
            unsigned elementMask = source.ReadUInt();
            desc.vertexElements_ = VertexBuffer::GetElements(elementMask);
        }
        else
        {
            desc.vertexElements_.clear();
            unsigned numElements = source.ReadUInt();
            if (!fitsIntoFile(numElements, sizeof(unsigned)))
                return fail();
            for (unsigned j = 0; j < numElements; ++j)
            {
                unsigned elementDesc = source.ReadUInt();
                auto type = (VertexElementType)(elementDesc & 0xffu);
                auto semantic = (VertexElementSemantic)((elementDesc >> 8u) & 0xffu);
                auto index = (unsigned char)((elementDesc >> 16u) & 0xffu);
                if (type >= MAX_VERTEX_ELEMENT_TYPES || semantic >= MAX_VERTEX_ELEMENT_SEMANTICS)
                    return fail();
                desc.vertexElements_.push_back(VertexElement(type, semantic, index));
            }
        }

        morphRangeStarts_[i] = source.ReadUInt();
        morphRangeCounts_[i] = source.ReadUInt();

        SharedPtr<VertexBuffer> buffer(MakeShared<VertexBuffer>(context_));
        unsigned vertexSize = VertexBuffer::GetVertexSize(desc.vertexElements_);
        const unsigned long long morphRangeEnd = static_cast<unsigned long long>(morphRangeStarts_[i]) + morphRangeCounts_[i];
        if ((vertexSize == 0 && desc.vertexCount_ != 0) || !fitsIntoFile(desc.vertexCount_, vertexSize)
            || morphRangeEnd > desc.vertexCount_)
            return fail();
        desc.dataSize_ = desc.vertexCount_ * vertexSize;

        buffer->SetDebugName(Format("Model '{}' Vertex Buffer #{}", GetName(), i));

        // Prepare vertex buffer data to be uploaded during EndLoad()
        if (async)
        {
            desc.data_ = new unsigned char[desc.dataSize_];
            source.Read(desc.data_.get(), desc.dataSize_);
        }
        else
        {
            // If not async loading, use locking to avoid extra allocation & copy
            desc.data_.reset(); // Make sure no previous data
            buffer->SetShadowed(true);
            buffer->SetSize(desc.vertexCount_, desc.vertexElements_);
            // An empty buffer cannot be mapped
            if (desc.dataSize_ != 0)
            {
                void* dest = buffer->Map();
                if (!dest)
                    return fail();
                source.Read(dest, desc.dataSize_);
                buffer->Unmap();
            }
        }

        memoryUse += sizeof(VertexBuffer) + desc.vertexCount_ * vertexSize;
        vertexBuffers_.push_back(buffer);
    }

    // Read index buffers
    unsigned numIndexBuffers = source.ReadUInt();
    if (!fitsIntoFile(numIndexBuffers, 2 * sizeof(unsigned)))
        return fail();
    indexBuffers_.reserve(numIndexBuffers);
    loadIBData_.resize(numIndexBuffers);
    for (unsigned i = 0; i < numIndexBuffers; ++i)
    {
        unsigned indexCount = source.ReadUInt();
        unsigned indexSize = source.ReadUInt();
        const bool isKnownSize = indexSize == sizeof(unsigned short) || indexSize == sizeof(unsigned);
        if ((!isKnownSize && indexCount != 0) || !fitsIntoFile(indexCount, indexSize))
            return fail();

        SharedPtr<IndexBuffer> buffer(MakeShared<IndexBuffer>(context_));
        buffer->SetDebugName(Format("Model '{}' Index Buffer #{}", GetName(), i));

        // Prepare index buffer data to be uploaded during EndLoad()
        loadIBData_[i].indexCount_ = indexCount;
        if (async)
        {
            loadIBData_[i].indexSize_ = indexSize;
            loadIBData_[i].dataSize_ = indexCount * indexSize;
            loadIBData_[i].data_ = new unsigned char[loadIBData_[i].dataSize_];
            source.Read(loadIBData_[i].data_.get(), loadIBData_[i].dataSize_);
        }
        else
        {
            // If not async loading, use locking to avoid extra allocation & copy
            loadIBData_[i].data_.reset(); // Make sure no previous data
            buffer->SetShadowed(true);
            buffer->SetSize(indexCount, indexSize > sizeof(unsigned short));
            if (indexCount != 0)
            {
                void* dest = buffer->Map();
                if (!dest)
                    return fail();
                source.Read(dest, indexCount * indexSize);
                buffer->Unmap();
            }
        }

        memoryUse += sizeof(IndexBuffer) + indexCount * indexSize;
        indexBuffers_.push_back(buffer);
    }

    // Read geometries
    unsigned numGeometries = source.ReadUInt();
    if (!fitsIntoFile(numGeometries, 2 * sizeof(unsigned)))
        return fail();
    geometries_.reserve(numGeometries);
    geometryBoneMappings_.reserve(numGeometries);
    geometryCenters_.reserve(numGeometries);
    loadGeometries_.resize(numGeometries);
    for (unsigned i = 0; i < numGeometries; ++i)
    {
        // Read bone mappings
        unsigned boneMappingCount = source.ReadUInt();
        if (!fitsIntoFile(boneMappingCount, sizeof(unsigned)))
            return fail();
        ea::vector<unsigned> boneMapping(boneMappingCount);
        for (unsigned j = 0; j < boneMappingCount; ++j)
            boneMapping[j] = source.ReadUInt();
        geometryBoneMappings_.push_back(boneMapping);

        unsigned numLodLevels = source.ReadUInt();
        if (!fitsIntoFile(numLodLevels, 6 * sizeof(unsigned)))
            return fail();
        ea::vector<SharedPtr<Geometry> > geometryLodLevels;
        geometryLodLevels.reserve(numLodLevels);
        loadGeometries_[i].resize(numLodLevels);

        for (unsigned j = 0; j < numLodLevels; ++j)
        {
            float distance = source.ReadFloat();
            auto type = (PrimitiveType)source.ReadUInt();

            unsigned vbRef = source.ReadUInt();
            unsigned ibRef = source.ReadUInt();
            unsigned indexStart = source.ReadUInt();
            unsigned indexCount = source.ReadUInt();

            if (vbRef >= vertexBuffers_.size())
            {
                URHO3D_LOGERROR("Vertex buffer index out of bounds");
                loadVBData_.clear();
                loadIBData_.clear();
                loadGeometries_.clear();
                return false;
            }
            if (ibRef >= indexBuffers_.size())
            {
                URHO3D_LOGERROR("Index buffer index out of bounds");
                loadVBData_.clear();
                loadIBData_.clear();
                loadGeometries_.clear();
                return false;
            }
            if (type > TRIANGLE_FAN)
                return fail();

            SharedPtr<Geometry> geometry(MakeShared<Geometry>(context_));
            geometry->SetLodDistance(distance);

            // Prepare geometry to be defined during EndLoad()
            loadGeometries_[i][j].type_ = type;
            loadGeometries_[i][j].vbRef_ = vbRef;
            loadGeometries_[i][j].ibRef_ = ibRef;
            loadGeometries_[i][j].indexStart_ = indexStart;
            loadGeometries_[i][j].indexCount_ = indexCount;

            geometryLodLevels.push_back(geometry);
            memoryUse += sizeof(Geometry);
        }

        geometries_.push_back(geometryLodLevels);
    }

    // Read morphs
    unsigned numMorphs = source.ReadUInt();
    if (!fitsIntoFile(numMorphs, 1 + sizeof(unsigned)))
        return fail();
    morphs_.reserve(numMorphs);
    for (unsigned i = 0; i < numMorphs; ++i)
    {
        ModelMorph newMorph;

        newMorph.name_ = source.ReadString();
        newMorph.nameHash_ = newMorph.name_;
        if (version >= morphWeightVersion)
            newMorph.weight_ = source.ReadFloat();
        unsigned numBuffers = source.ReadUInt();
        if (!fitsIntoFile(numBuffers, 3 * sizeof(unsigned)))
            return fail();

        for (unsigned j = 0; j < numBuffers; ++j)
        {
            VertexBufferMorph newBuffer;
            unsigned bufferIndex = source.ReadUInt();

            newBuffer.elementMask_ = VertexMaskFlags(source.ReadUInt());
            newBuffer.vertexCount_ = source.ReadUInt();

            // Base size: size of each vertex index
            unsigned vertexSize = sizeof(unsigned);
            // Add size of individual elements
            if (newBuffer.elementMask_ & MASK_POSITION)
                vertexSize += sizeof(Vector3);
            if (newBuffer.elementMask_ & MASK_NORMAL)
                vertexSize += sizeof(Vector3);
            if (newBuffer.elementMask_ & MASK_TANGENT)
                vertexSize += sizeof(Vector3);
            if (bufferIndex >= vertexBuffers_.size() || !fitsIntoFile(newBuffer.vertexCount_, vertexSize))
                return fail();
            newBuffer.dataSize_ = newBuffer.vertexCount_ * vertexSize;
            newBuffer.morphData_ = new unsigned char[newBuffer.dataSize_];

            source.Read(newBuffer.morphData_.get(), newBuffer.dataSize_);

            const unsigned numVertices = loadVBData_[bufferIndex].vertexCount_;
            for (unsigned k = 0; k < newBuffer.vertexCount_; ++k)
            {
                unsigned vertexIndex{};
                memcpy(&vertexIndex, newBuffer.morphData_.get() + k * vertexSize, sizeof(vertexIndex));
                if (vertexIndex >= numVertices)
                    return fail();
            }

            newMorph.buffers_[bufferIndex] = newBuffer;
            memoryUse += sizeof(VertexBufferMorph) + newBuffer.vertexCount_ * vertexSize;
        }

        morphs_.push_back(newMorph);
        memoryUse += sizeof(ModelMorph);
    }

    // Read skeleton
    if (!skeleton_.Load(source))
        return fail();
    memoryUse += skeleton_.GetNumBones() * sizeof(Bone);

    for (const auto& boneMapping : geometryBoneMappings_)
    {
        for (const unsigned boneIndex : boneMapping)
        {
            if (boneIndex >= skeleton_.GetNumBones())
                return fail();
        }
    }

    // Read bounding box. If any read above was short, nothing is left for it
    if (!fitsIntoFile(1, 2 * sizeof(Vector3)))
        return fail();
    boundingBox_ = source.ReadBoundingBox();

    // Read geometry centers
    for (unsigned i = 0; i < geometries_.size() && !source.IsEof(); ++i)
        geometryCenters_.push_back(source.ReadVector3());
    while (geometryCenters_.size() < geometries_.size())
        geometryCenters_.push_back(Vector3::ZERO);
    memoryUse += sizeof(Vector3) * geometries_.size();

    // Read metadata
    auto* cache = GetSubsystem<ResourceCache>();
    ea::string xmlName = ReplaceExtension(GetName(), ".xml");
    SharedPtr<XMLFile> file(cache->GetTempResource<XMLFile>(xmlName, false));
    if (file)
        SetMetadata(CreateMetadataFromXML(file->GetRoot()));

    SetMemoryUse(memoryUse);
    return true;
}

bool Model::EndLoad()
{
    // Upload vertex buffer data
    for (unsigned i = 0; i < vertexBuffers_.size(); ++i)
    {
        VertexBuffer* buffer = vertexBuffers_[i];
        VertexBufferDesc& desc = loadVBData_[i];
        if (desc.data_)
        {
            buffer->SetShadowed(true);
            buffer->SetSize(desc.vertexCount_, desc.vertexElements_);
            buffer->Update(desc.data_.get());
        }
    }

    // Upload index buffer data
    for (unsigned i = 0; i < indexBuffers_.size(); ++i)
    {
        IndexBuffer* buffer = indexBuffers_[i];
        IndexBufferDesc& desc = loadIBData_[i];
        if (desc.data_)
        {
            buffer->SetShadowed(true);
            buffer->SetSize(desc.indexCount_, desc.indexSize_ > sizeof(unsigned short));
            buffer->Update(desc.data_.get());
        }
    }

    // Set up geometries
    for (unsigned i = 0; i < geometries_.size(); ++i)
    {
        for (unsigned j = 0; j < geometries_[i].size(); ++j)
        {
            Geometry* geometry = geometries_[i][j];
            GeometryDesc& desc = loadGeometries_[i][j];
            geometry->SetVertexBuffer(0, vertexBuffers_[desc.vbRef_]);
            geometry->SetIndexBuffer(indexBuffers_[desc.ibRef_]);

            // The vertex range comes from the indices, so this also rejects an index outside of the vertex buffer
            const auto indexEnd = static_cast<unsigned long long>(desc.indexStart_) + desc.indexCount_;
            const bool isValidRange = indexEnd <= indexBuffers_[desc.ibRef_]->GetIndexCount()
                && geometry->SetDrawRange(desc.type_, desc.indexStart_, desc.indexCount_)
                && (desc.indexCount_ == 0 || geometry->GetVertexCount() != 0)
                && static_cast<unsigned long long>(geometry->GetVertexStart()) + geometry->GetVertexCount()
                    <= vertexBuffers_[desc.vbRef_]->GetVertexCount();
            if (!isValidRange)
            {
                URHO3D_LOGERROR("{} is a damaged model file", GetName());
                return false;
            }
        }
    }

    loadVBData_.clear();
    loadIBData_.clear();
    loadGeometries_.clear();
    return true;
}

bool Model::Save(Serializer& dest) const
{
    // Write ID
    if (!dest.WriteFileID("UMD3"))
        return false;

    bool success = dest.WriteUInt(currentVersion);

    // Write vertex buffers
    success &= dest.WriteUInt(vertexBuffers_.size());
    for (unsigned i = 0; i < vertexBuffers_.size(); ++i)
    {
        VertexBuffer* buffer = vertexBuffers_[i];
        success &= dest.WriteUInt(buffer->GetVertexCount());
        const ea::vector<VertexElement>& elements = buffer->GetElements();
        success &= dest.WriteUInt(elements.size());
        for (unsigned j = 0; j < elements.size(); ++j)
        {
            unsigned elementDesc = ((unsigned)elements[j].type_) |
                (((unsigned)elements[j].semantic_) << 8u) |
                (((unsigned)elements[j].index_) << 16u);
            success &= dest.WriteUInt(elementDesc);
        }
        success &= dest.WriteUInt(morphRangeStarts_[i]);
        success &= dest.WriteUInt(morphRangeCounts_[i]);
        const unsigned dataSize = buffer->GetVertexCount() * buffer->GetVertexSize();
        success &= (dataSize == 0 || buffer->GetShadowData()) && dest.Write(buffer->GetShadowData(), dataSize) == dataSize;
    }
    // Write index buffers
    success &= dest.WriteUInt(indexBuffers_.size());
    for (unsigned i = 0; i < indexBuffers_.size(); ++i)
    {
        IndexBuffer* buffer = indexBuffers_[i];
        success &= dest.WriteUInt(buffer->GetIndexCount());
        success &= dest.WriteUInt(buffer->GetIndexSize());
        const unsigned dataSize = buffer->GetIndexCount() * buffer->GetIndexSize();
        success &= (dataSize == 0 || buffer->GetShadowData()) && dest.Write(buffer->GetShadowData(), dataSize) == dataSize;
    }
    // Write geometries
    success &= dest.WriteUInt(geometries_.size());
    for (unsigned i = 0; i < geometries_.size(); ++i)
    {
        // Write bone mappings
        success &= dest.WriteUInt(geometryBoneMappings_[i].size());
        for (unsigned j = 0; j < geometryBoneMappings_[i].size(); ++j)
            success &= dest.WriteUInt(geometryBoneMappings_[i][j]);

        // Write the LOD levels
        success &= dest.WriteUInt(geometries_[i].size());
        for (unsigned j = 0; j < geometries_[i].size(); ++j)
        {
            Geometry* geometry = geometries_[i][j];
            unsigned vertexBufferIndex{};
            unsigned indexBufferIndex{};
            const bool isEmpty = geometry && geometry->GetVertexCount() == 0 && geometry->GetIndexCount() == 0;
            if (!geometry || geometry->GetNumVertexBuffers() > 1
                || !LookupBuffer(vertexBufferIndex, geometry->GetVertexBuffer(0), vertexBuffers_, isEmpty)
                || !LookupBuffer(indexBufferIndex, geometry->GetIndexBuffer(), indexBuffers_, isEmpty))
            {
                URHO3D_LOGERROR("Cannot save model {}: geometry {} LOD {} uses an absent or unknown buffer", GetName(), i, j);
                return false;
            }

            success &= dest.WriteFloat(geometry->GetLodDistance());
            success &= dest.WriteUInt(geometry->GetPrimitiveType());
            success &= dest.WriteUInt(vertexBufferIndex);
            success &= dest.WriteUInt(indexBufferIndex);
            success &= dest.WriteUInt(geometry->GetIndexStart());
            success &= dest.WriteUInt(geometry->GetIndexCount());
        }
    }

    // Write morphs
    success &= dest.WriteUInt(morphs_.size());
    for (unsigned i = 0; i < morphs_.size(); ++i)
    {
        success &= dest.WriteString(morphs_[i].name_);
        success &= dest.WriteFloat(morphs_[i].weight_);
        success &= dest.WriteUInt(morphs_[i].buffers_.size());

        // Write morph vertex buffers
        for (auto j = morphs_[i].buffers_.begin();
             j != morphs_[i].buffers_.end(); ++j)
        {
            success &= dest.WriteUInt(j->first);
            success &= dest.WriteUInt(j->second.elementMask_);
            success &= dest.WriteUInt(j->second.vertexCount_);

            // Base size: size of each vertex index
            unsigned vertexSize = sizeof(unsigned);
            // Add size of individual elements
            if (j->second.elementMask_ & MASK_POSITION)
                vertexSize += sizeof(Vector3);
            if (j->second.elementMask_ & MASK_NORMAL)
                vertexSize += sizeof(Vector3);
            if (j->second.elementMask_ & MASK_TANGENT)
                vertexSize += sizeof(Vector3);

            const unsigned dataSize = vertexSize * j->second.vertexCount_;
            success &= dest.Write(j->second.morphData_.get(), dataSize) == dataSize;
        }
    }

    // Write skeleton
    success &= skeleton_.Save(dest);

    // Write bounding box
    success &= dest.WriteBoundingBox(boundingBox_);

    // Write geometry centers
    for (unsigned i = 0; i < geometryCenters_.size(); ++i)
        success &= dest.WriteVector3(geometryCenters_[i]);

    // Write metadata
    if (HasMetadata())
    {
        auto vfs = GetSubsystem<VirtualFileSystem>();
        const ea::string xmlName = ReplaceExtension(dest.GetName(), ".xml");
        if (auto destXmlFile = vfs->OpenFile(xmlName, FILE_WRITE))
        {
            SharedPtr<XMLFile> xml(MakeShared<XMLFile>(context_));
            XMLElement rootElem = xml->CreateRoot("model");
            SaveMetadataToXML(rootElem);

            success &= xml->Save(*destXmlFile);
        }
        else
            URHO3D_LOGWARNING("Can not save model metadata when not saving into a file");
    }

    if (!success)
        URHO3D_LOGERROR("Cannot write model file {}", dest.GetName());
    return success;
}

void Model::SetBoundingBox(const BoundingBox& box)
{
    boundingBox_ = box;
}

bool Model::SetVertexBuffers(const ea::vector<SharedPtr<VertexBuffer> >& buffers, const ea::vector<unsigned>& morphRangeStarts,
    const ea::vector<unsigned>& morphRangeCounts)
{
    for (unsigned i = 0; i < buffers.size(); ++i)
    {
        if (!buffers[i])
        {
            URHO3D_LOGERROR("Null model vertex buffers specified");
            return false;
        }
        if (!buffers[i]->IsShadowed())
        {
            URHO3D_LOGERROR("Model vertex buffers must be shadowed");
            return false;
        }
    }

    vertexBuffers_ = buffers;
    morphRangeStarts_.resize(buffers.size());
    morphRangeCounts_.resize(buffers.size());

    // If morph ranges are not specified for buffers, assume to be zero
    for (unsigned i = 0; i < buffers.size(); ++i)
    {
        morphRangeStarts_[i] = i < morphRangeStarts.size() ? morphRangeStarts[i] : 0;
        morphRangeCounts_[i] = i < morphRangeCounts.size() ? morphRangeCounts[i] : 0;
    }

    return true;
}

bool Model::SetIndexBuffers(const ea::vector<SharedPtr<IndexBuffer> >& buffers)
{
    for (unsigned i = 0; i < buffers.size(); ++i)
    {
        if (!buffers[i])
        {
            URHO3D_LOGERROR("Null model index buffers specified");
            return false;
        }
        if (!buffers[i]->IsShadowed())
        {
            URHO3D_LOGERROR("Model index buffers must be shadowed");
            return false;
        }
    }

    indexBuffers_ = buffers;
    return true;
}

void Model::SetNumGeometries(unsigned num)
{
    geometries_.resize(num);
    geometryBoneMappings_.resize(num);
    geometryCenters_.resize(num);

    // For easier creation of from-scratch geometry, ensure that all geometries start with at least 1 LOD level (0 makes no sense)
    for (unsigned i = 0; i < geometries_.size(); ++i)
    {
        if (geometries_[i].empty())
            geometries_[i].resize(1);
    }
}

bool Model::SetNumGeometryLodLevels(unsigned index, unsigned num)
{
    if (index >= geometries_.size())
    {
        URHO3D_LOGERROR("Geometry index out of bounds");
        return false;
    }
    if (!num)
    {
        URHO3D_LOGERROR("Zero LOD levels not allowed");
        return false;
    }

    geometries_[index].resize(num);
    return true;
}

bool Model::SetGeometry(unsigned index, unsigned lodLevel, Geometry* geometry)
{
    if (index >= geometries_.size())
    {
        URHO3D_LOGERROR("Geometry index out of bounds");
        return false;
    }
    if (lodLevel >= geometries_[index].size())
    {
        URHO3D_LOGERROR("LOD level index out of bounds");
        return false;
    }

    geometries_[index][lodLevel] = geometry;
    return true;
}

bool Model::SetGeometryCenter(unsigned index, const Vector3& center)
{
    if (index >= geometryCenters_.size())
    {
        URHO3D_LOGERROR("Geometry index out of bounds");
        return false;
    }

    geometryCenters_[index] = center;
    return true;
}

void Model::SetSkeleton(const Skeleton& skeleton)
{
    skeleton_ = skeleton;
}

void Model::SetGeometryBoneMappings(const ea::vector<ea::vector<unsigned> >& geometryBoneMappings)
{
    geometryBoneMappings_ = geometryBoneMappings;
}

void Model::SetMorphs(const ea::vector<ModelMorph>& morphs)
{
    morphs_ = morphs;
}

SharedPtr<Model> Model::Clone(const ea::string& cloneName) const
{
    SharedPtr<Model> ret(MakeShared<Model>(context_));

    ret->SetName(cloneName);
    ret->SetMetadata(GetMetadata());
    ret->boundingBox_ = boundingBox_;
    ret->skeleton_ = skeleton_;
    ret->geometryBoneMappings_ = geometryBoneMappings_;
    ret->geometryCenters_ = geometryCenters_;
    ret->morphs_ = morphs_;
    ret->morphRangeStarts_ = morphRangeStarts_;
    ret->morphRangeCounts_ = morphRangeCounts_;

    // Deep copy vertex/index buffers
    ea::unordered_map<VertexBuffer*, VertexBuffer*> vbMapping;
    for (auto i = vertexBuffers_.begin(); i != vertexBuffers_.end(); ++i)
    {
        VertexBuffer* origBuffer = *i;
        SharedPtr<VertexBuffer> cloneBuffer;

        if (origBuffer)
        {
            cloneBuffer = MakeShared<VertexBuffer>(context_);
            cloneBuffer->SetDebugName(origBuffer->GetDebugName());
            cloneBuffer->SetShadowed(origBuffer->IsShadowed());
            cloneBuffer->SetSize(origBuffer->GetVertexCount(), origBuffer->GetElements(), origBuffer->IsDynamic());
            if (origBuffer->IsShadowed())
                cloneBuffer->Update(origBuffer->GetShadowData());
            else
                URHO3D_LOGERROR("Failed to read original vertex buffer");
            vbMapping[origBuffer] = cloneBuffer;
        }

        ret->vertexBuffers_.push_back(cloneBuffer);
    }

    ea::unordered_map<IndexBuffer*, IndexBuffer*> ibMapping;
    for (auto i = indexBuffers_.begin(); i != indexBuffers_.end(); ++i)
    {
        IndexBuffer* origBuffer = *i;
        SharedPtr<IndexBuffer> cloneBuffer;

        if (origBuffer)
        {
            cloneBuffer = MakeShared<IndexBuffer>(context_);
            cloneBuffer->SetDebugName(origBuffer->GetDebugName());
            cloneBuffer->SetShadowed(origBuffer->IsShadowed());
            cloneBuffer->SetSize(origBuffer->GetIndexCount(), origBuffer->GetIndexSize() == sizeof(unsigned),
                origBuffer->IsDynamic());
            if (origBuffer->IsShadowed())
                cloneBuffer->Update(origBuffer->GetShadowData());
            else
                URHO3D_LOGERROR("Failed to read original index buffer");
            ibMapping[origBuffer] = cloneBuffer;
        }

        ret->indexBuffers_.push_back(cloneBuffer);
    }

    // Deep copy all the geometry LOD levels and refer to the copied vertex/index buffers
    ret->geometries_.resize(geometries_.size());
    for (unsigned i = 0; i < geometries_.size(); ++i)
    {
        ret->geometries_[i].resize(geometries_[i].size());
        for (unsigned j = 0; j < geometries_[i].size(); ++j)
        {
            SharedPtr<Geometry> cloneGeometry;
            Geometry* origGeometry = geometries_[i][j];

            if (origGeometry)
            {
                cloneGeometry = MakeShared<Geometry>(context_);
                cloneGeometry->SetIndexBuffer(ibMapping[origGeometry->GetIndexBuffer()]);
                unsigned numVbs = origGeometry->GetNumVertexBuffers();
                for (unsigned k = 0; k < numVbs; ++k)
                {
                    cloneGeometry->SetVertexBuffer(k, vbMapping[origGeometry->GetVertexBuffer(k)]);
                }
                cloneGeometry->SetDrawRange(origGeometry->GetPrimitiveType(), origGeometry->GetIndexStart(),
                    origGeometry->GetIndexCount(), origGeometry->GetVertexStart(), origGeometry->GetVertexCount(), false);
                cloneGeometry->SetLodDistance(origGeometry->GetLodDistance());
            }

            ret->geometries_[i][j] = cloneGeometry;
        }
    }


    // Deep copy the morph data (if any) to allow modifying it
    for (auto i = ret->morphs_.begin(); i != ret->morphs_.end(); ++i)
    {
        ModelMorph& morph = *i;
        for (auto j = morph.buffers_.begin(); j !=
            morph.buffers_.end(); ++j)
        {
            VertexBufferMorph& vbMorph = j->second;
            if (vbMorph.dataSize_)
            {
                ea::shared_array<unsigned char> cloneData(new unsigned char[vbMorph.dataSize_]);
                memcpy(cloneData.get(), vbMorph.morphData_.get(), vbMorph.dataSize_);
                vbMorph.morphData_ = cloneData;
            }
        }
    }

    ret->SetMemoryUse(GetMemoryUse());

    return ret;
}

unsigned Model::GetNumGeometryLodLevels(unsigned index) const
{
    return index < geometries_.size() ? geometries_[index].size() : 0;
}

Geometry* Model::GetGeometry(unsigned index, unsigned lodLevel) const
{
    if (index >= geometries_.size() || geometries_[index].empty())
        return nullptr;

    if (lodLevel >= geometries_[index].size())
        lodLevel = geometries_[index].size() - 1;

    return geometries_[index][lodLevel];
}

const ModelMorph* Model::GetMorph(unsigned index) const
{
    return index < morphs_.size() ? &morphs_[index] : nullptr;
}

const ModelMorph* Model::GetMorph(const ea::string& name) const
{
    return GetMorph(StringHash(name));
}

const ModelMorph* Model::GetMorph(StringHash nameHash) const
{
    for (auto i = morphs_.begin(); i != morphs_.end(); ++i)
    {
        if (i->nameHash_ == nameHash)
            return &(*i);
    }

    return nullptr;
}

unsigned Model::GetMorphRangeStart(unsigned bufferIndex) const
{
    return bufferIndex < vertexBuffers_.size() ? morphRangeStarts_[bufferIndex] : 0;
}

unsigned Model::GetMorphRangeCount(unsigned bufferIndex) const
{
    return bufferIndex < vertexBuffers_.size() ? morphRangeCounts_[bufferIndex] : 0;
}

}
