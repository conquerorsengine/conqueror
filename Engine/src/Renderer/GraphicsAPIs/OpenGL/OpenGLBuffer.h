#pragma once

#include "Renderer/RHI/Buffer.h"

namespace Conqueror
{
    class OpenGLVertexBuffer : public VertexBuffer
    {
    public:
        OpenGLVertexBuffer(uint32_t size);
        OpenGLVertexBuffer(float* vertices, uint32_t size);
        virtual ~OpenGLVertexBuffer();

        virtual void Bind() const override;
        virtual void Unbind() const override;

        virtual void SetData(const void* data, uint32_t size) override;
        virtual void SetSubData(const void* data, uint32_t offset, uint32_t size) override;

        virtual const BufferLayout& GetLayout() const override { return m_Layout; }
        virtual void SetLayout(const BufferLayout& layout) override { m_Layout = layout; }

    private:
        // Turns a buffer created as static and updated later (cloth, edited terrain) into dynamic use while keeping its
        // content (the driver printed a GL_STATIC_DRAW performance warning at every update)
        void MakeDynamic(const void* fullData);

        uint32_t m_RendererID{};
        uint32_t m_Capacity = 0;
        bool m_Dynamic = false;
        BufferLayout m_Layout;
    };

    class OpenGLIndexBuffer : public IndexBuffer
    {
    public:
        OpenGLIndexBuffer(uint32_t* indices, uint32_t count);
        virtual ~OpenGLIndexBuffer();

        virtual void Bind() const override;
        virtual void Unbind() const override;

        virtual uint32_t GetCount() const override { return m_Count; }
        virtual void SetData(const void* data, uint32_t count) override;

    private:
        uint32_t m_RendererID;
        uint32_t m_Count = 0;
        uint32_t m_Capacity = 0;
    };
}
