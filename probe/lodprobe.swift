// Which mip level does the graphics card read? A texture whose level i holds the value i; one row per footprint, sampler and way of giving the bias
import Metal
import Foundation
let dev = MTLCreateSystemDefaultDevice()!
print("device:", dev.name)
let src = """
#include <metal_stdlib>
using namespace metal;
struct V { float4 p [[position]]; float2 uv; };
struct P { float2 du; float2 dv; float bias; int mode; };
vertex V vs(uint i [[vertex_id]], constant P& p [[buffer(0)]]) {
  float2 c = float2((i << 1) & 2, i & 2); V o; o.p = float4(c * 2.0 - 1.0, 0, 1);
  float2 px = float2(c.x, 1.0 - c.y) * 64.0; o.uv = px.x * p.du + px.y * p.dv; return o; }
fragment float4 fs(V in [[stage_in]], constant P& p [[buffer(0)]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]]) {
  if (p.mode == 0) return t.sample(s, in.uv, bias(p.bias));
  float k = exp2(p.bias);
  if (p.mode == 1) return t.sample(s, in.uv, gradient2d(dfdx(in.uv) * k, dfdy(in.uv) * k));
  return float4(t.calculate_unclamped_lod(s, in.uv)); }
"""
let lib = try! dev.makeLibrary(source: src, options: nil)
let pd = MTLRenderPipelineDescriptor()
pd.vertexFunction = lib.makeFunction(name: "vs"); pd.fragmentFunction = lib.makeFunction(name: "fs"); pd.colorAttachments[0].pixelFormat = .rgba32Float
let pso = try! dev.makeRenderPipelineState(descriptor: pd)
let N = 1024
let td = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .r16Float, width: N, height: N, mipmapped: true); td.usage = .shaderRead; td.storageMode = .shared
let tex = dev.makeTexture(descriptor: td)!
for l in 0..<tex.mipmapLevelCount { let w = max(N >> l, 1); let d = [Float16](repeating: Float16(l), count: w * w)
  d.withUnsafeBytes { tex.replace(region: MTLRegionMake2D(0, 0, w, w), mipmapLevel: l, withBytes: $0.baseAddress!, bytesPerRow: w * 2) } }
let rd = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: 64, height: 64, mipmapped: false); rd.usage = [.renderTarget, .shaderRead]; rd.storageMode = .shared
let rt = dev.makeTexture(descriptor: rd)!
let q = dev.makeCommandQueue()!
struct P { var du: SIMD2<Float>; var dv: SIMD2<Float>; var bias: Float; var mode: Int32 }
func sampler(_ a: Int) -> MTLSamplerState { let d = MTLSamplerDescriptor(); d.minFilter = .linear; d.magFilter = .linear; d.mipFilter = .linear; d.sAddressMode = .repeat; d.tAddressMode = .repeat; d.maxAnisotropy = a; return dev.makeSamplerState(descriptor: d)! }
func run(_ p: P, _ s: MTLSamplerState) -> Float {
  var p = p; let c = q.makeCommandBuffer()!; let r = MTLRenderPassDescriptor(); r.colorAttachments[0].texture = rt; r.colorAttachments[0].loadAction = .clear; r.colorAttachments[0].storeAction = .store
  let e = c.makeRenderCommandEncoder(descriptor: r)!; e.setRenderPipelineState(pso); e.setVertexBytes(&p, length: MemoryLayout<P>.stride, index: 0); e.setFragmentBytes(&p, length: MemoryLayout<P>.stride, index: 0)
  e.setFragmentTexture(tex, index: 0); e.setFragmentSamplerState(s, index: 0); e.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3); e.endEncoding(); c.commit(); c.waitUntilCompleted()
  var b = [Float](repeating: 0, count: 4 * 64 * 64); rt.getBytes(&b, bytesPerRow: 64 * 16, from: MTLRegionMake2D(0, 0, 64, 64), mipmapLevel: 0)
  var m: Float = 0; for y in 16..<48 { for x in 16..<48 { m += b[4 * (y * 64 + x)] } }; return m / 1024 }
let t = Float(1) / Float(N)
for (name, du, dv) in [("round, level 3", SIMD2<Float>(8 * t, 0), SIMD2<Float>(0, 8 * t)), ("round, level 1.5", SIMD2<Float>(2.828 * t, 0), SIMD2<Float>(0, 2.828 * t)),
                       ("long 4 : 1, levels 5 / 3", SIMD2<Float>(32 * t, 0), SIMD2<Float>(0, 8 * t)), ("long 2 : 1, levels 4 / 3", SIMD2<Float>(16 * t, 0), SIMD2<Float>(0, 8 * t)),
                       ("long 1.3 : 1, levels 3.38 / 3", SIMD2<Float>(10.4 * t, 0), SIMD2<Float>(0, 8 * t)), ("turned 45 degrees, 4 : 1", SIMD2<Float>(22.6 * t, 5.66 * t), SIMD2<Float>(-22.6 * t, 5.66 * t))] {
  for a in [1, 4, 8, 16] { let s = sampler(a); var line = "\(name), anisotropy \(a): hardware lod \(String(format: "%.2f", run(P(du: du, dv: dv, bias: 0, mode: 2), s)))"
    for b in [Float(0), -0.5, -0.585, -1, -1.5] { line += String(format: " | %.3f: bias %.2f grad %.2f", b, run(P(du: du, dv: dv, bias: b, mode: 0), s), run(P(du: du, dv: dv, bias: b, mode: 1), s)) }
    print(line) } }
