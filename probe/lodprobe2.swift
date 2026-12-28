// Three ways of giving a texture read a bias, at every angle and length of the footprint: the level read against the right one,
// log2(max(short axis, long axis / anisotropy)) + bias
import Metal
import Foundation
let dev = MTLCreateSystemDefaultDevice()!
let src = """
#include <metal_stdlib>
using namespace metal;
struct V { float4 p [[position]]; float2 uv; };
struct P { float2 du; float2 dv; float bias; int mode; };
vertex V vs(uint i [[vertex_id]], constant P& p [[buffer(0)]]) {
  float2 c = float2((i << 1) & 2, i & 2); V o; o.p = float4(c * 2.0 - 1.0, 0, 1);
  float2 px = float2(c.x, 1.0 - c.y) * 16.0; o.uv = px.x * p.du + px.y * p.dv; return o; }
fragment float4 fs(V in [[stage_in]], constant P& p [[buffer(0)]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]]) {
  if (p.mode == 0) return t.sample(s, in.uv, bias(p.bias));
  float k = exp2(p.bias); float2 dx = dfdx(in.uv), dy = dfdy(in.uv);
  if (p.mode == 2) {
    float2 ts = float2(t.get_width(), t.get_height()); float2 x = dx * ts, y = dy * ts;
    float a = 0.5 * (dot(x, x) - dot(y, y)), b = dot(x, y), h = sqrt(a * a + b * b);
    float c2 = h > 0.0 ? a / h : 1.0;
    float c = sqrt(0.5 + 0.5 * c2), s1 = sqrt(max(0.5 - 0.5 * c2, 0.0)); s1 = b < 0.0 ? -s1 : s1;
    float2 major = dx * c + dy * s1; dy = dy * c - dx * s1; dx = major; }
  return t.sample(s, in.uv, gradient2d(dx * k, dy * k)); }
"""
let lib = try! dev.makeLibrary(source: src, options: nil)
let pd = MTLRenderPipelineDescriptor()
pd.vertexFunction = lib.makeFunction(name: "vs"); pd.fragmentFunction = lib.makeFunction(name: "fs"); pd.colorAttachments[0].pixelFormat = .rgba32Float
let pso = try! dev.makeRenderPipelineState(descriptor: pd)
let N = 1024, W = 16
let td = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .r16Unorm, width: N, height: N, mipmapped: true); td.usage = .shaderRead; td.storageMode = .managed
let tex = dev.makeTexture(descriptor: td)!
for l in 0..<tex.mipmapLevelCount { let w = max(N >> l, 1); let d = [UInt16](repeating: UInt16(l * 6000), count: w * w)
  d.withUnsafeBytes { tex.replace(region: MTLRegionMake2D(0, 0, w, w), mipmapLevel: l, withBytes: $0.baseAddress!, bytesPerRow: w * 2) } }
let q = dev.makeCommandQueue()!
struct P { var du: SIMD2<Float>; var dv: SIMD2<Float>; var bias: Float; var mode: Int32 }
func sampler(_ a: Int) -> MTLSamplerState { let d = MTLSamplerDescriptor(); d.minFilter = .linear; d.magFilter = .linear; d.mipFilter = .linear; d.sAddressMode = .repeat; d.tAddressMode = .repeat; d.maxAnisotropy = a; return dev.makeSamplerState(descriptor: d)! }
// All cases of one table in one picture: a tile per case
let T = 64
let rd = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: T * W, height: W, mipmapped: false); rd.usage = [.renderTarget, .shaderRead]; rd.storageMode = .managed
let rt = dev.makeTexture(descriptor: rd)!
func run(_ ps: [P], _ s: MTLSamplerState) -> [Float] {
  let c = q.makeCommandBuffer()!; let r = MTLRenderPassDescriptor(); r.colorAttachments[0].texture = rt; r.colorAttachments[0].loadAction = .clear; r.colorAttachments[0].storeAction = .store
  let e = c.makeRenderCommandEncoder(descriptor: r)!; e.setRenderPipelineState(pso); e.setFragmentTexture(tex, index: 0); e.setFragmentSamplerState(s, index: 0)
  for (i, p0) in ps.enumerated() { var p = p0; e.setViewport(MTLViewport(originX: Double(i * W), originY: 0, width: Double(W), height: Double(W), znear: 0, zfar: 1)); e.setScissorRect(MTLScissorRect(x: i * W, y: 0, width: W, height: W))
    e.setVertexBytes(&p, length: MemoryLayout<P>.stride, index: 0); e.setFragmentBytes(&p, length: MemoryLayout<P>.stride, index: 0); e.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3) }
  e.endEncoding(); let bl = c.makeBlitCommandEncoder()!; bl.synchronize(resource: rt); bl.endEncoding(); c.commit(); c.waitUntilCompleted()
  var b = [Float](repeating: 0, count: 4 * T * W * W); rt.getBytes(&b, bytesPerRow: T * W * 16, from: MTLRegionMake2D(0, 0, T * W, W), mipmapLevel: 0)
  return ps.indices.map { i in var m: Float = 0; for y in 4..<12 { for x in 4..<12 { m += b[4 * (y * T * W + i * W + x)] } }; return m / 64 * 65535 / 6000 } }
let t = Float(1) / Float(N)
print("device:", dev.name)
for a in [2, 4, 8, 16] { let s = sampler(a)
  for bias in [Float(0), -0.585, -1, -1.5] { for ratio in [Float(1), 2, 4, 8] {
    var line = "anisotropy \(a), bias \(bias), \(Int(ratio)) : 1"
    for mode in [Int32(0), 1, 2] {
      var ps = [P](); for i in 0..<16 { for j in 0..<4 { let f = Float(i) * .pi / 16, g = Float(j) * .pi / 8   // f: the footprint in the texture, g: on the screen
        let M = SIMD2<Float>(cos(f), sin(f)) * 8 * ratio * t, m = SIMD2<Float>(-sin(f), cos(f)) * 8 * t
        ps.append(P(du: M * cos(g) - m * sin(g), dv: M * sin(g) + m * cos(g), bias: bias, mode: mode)) } }
      let right = log2(max(8, 8 * ratio / Float(a))) + bias; let e = run(ps, s).map { $0 - right }
      line += String(format: " | %@ mean %+.2f, from %+.2f to %+.2f", ["bias()", "derivatives", "axes"][Int(mode)] as NSString, e.reduce(0, +) / 64, e.min()!, e.max()!) }
    print(line) } } }
