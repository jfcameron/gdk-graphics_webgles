# gdk-graphics_webgles
An implementation of [gdk-graphics](https://github.com/jfcameron/gdk-graphics) using OpenGL Embedded Systems 2.0 and WebGL 1.0, and desktop OpenGL 2.0 where neither is native.

API documentation: https://jfcameron.github.io/gdk-graphics_webgles/

## Getting Started
Install cmake 3.21 or greater, and a c++20 compatible compiler. On Linux, the tests and demos also need X11 or Wayland development files, as GLFW does.
```
# initialize the tree
git submodule update --init --recursive

# generate the script to build the library, its tests and its demos on linux using gcc
cmake --preset linux-gcc

# build them
cmake --build --preset linux-gcc

# run the tests: they open a window, so give them a display
ctest --preset linux-gcc
```
Without a display, `xvfb-run -a ctest --preset linux-gcc` runs them on a virtual one, with Mesa's software rasteriser. See `CMakePresets.json` for the full list of supported platforms and compilers. See `.github/workflows/ci.yml` to see how CI runners build it on different platforms.

To use it from another project, add it with `add_subdirectory` and link `gdk::graphics_webgles`, or install it and `find_package(gdk-graphics_webgles)`. `gdk::graphics_webgles_profile` alone gives the ES 2 and WebGL 1 profiles and the shader check, without GL; `gdk::graphics_webgles_skinning` alone gives skinning in a vertex shader, without GL.

## Using it
`webgl1es2_context::make` makes a context in the GL context current on the calling thread. Everything made from it is used there, with that context current: nothing is thread-safe.

Beyond the interface, the context offers:
- `make_shader`, from GLSL ES 1.00 source, checked against the context's profile;
- `take_counts`, the draws and program changes since it was last asked;
- `update_from`, in the browser, which draws a VideoFrame, an image or a canvas into a texture on the GPU;
- `adopt`, where GL's context is EGL's, which samples an EGLImage, a hardware decoder's frame say, in place.

### Volume textures
ES 2 and WebGL 1 have no 3D textures, so a `volume_texture` is packed into a square 2D texture, its bytes in order: a cube whose edge L is a perfect square (4, 9, 16, 25...) packs into a texture L times sqrt(L) across, 64 for an edge of 16. Anything else is refused, as is a volume past the profile's largest and a packed texture past the device's or the profile's largest. Every shader is given `gdk_volume`, which reads one at a position 0 to 1 on each axis, wrapped and filtered as it was made, from the uniforms its material sets for it where the shader declares them:

```glsl
uniform sampler2D _Light;
uniform mediump float _Light_Size;   // the edge
uniform mediump vec3 _Light_Wrap;    // each axis: 0 clamped, 1 repeat, 2 mirrored
uniform mediump float _Light_Smooth; // 1 where it blends the eight voxels around the position

varying highp vec3 v_Position;

void main() { gl_FragColor = gdk_volume(_Light, _Light_Size, _Light_Wrap, _Light_Smooth, v_Position); }
```

`gdk_texture3D(volume, size, vec2(0.5), index)` reads a voxel by its integer index, clamped, and `gdk_texture3D_trilinear` blends at a position in voxels. Smooth reads are eight texture reads, so cost eight times a sharp one. The voxel demo reads its blocks and its light this way.

### Skinning
A skinned mesh is posed in its vertex shader (`ext/webgl1es2_skinning.h`, namespace `gdk::graphics::ext`), linked as `gdk::graphics_webgles_skinning`, which needs no GL. `es2_skinning(bones)` is GLSL ES 1.00 for the start of one: the attributes `a_Joints` (a vertex's two bones) and `a_Weight` (how much the first moves it), the uniform array `_Bones` (each bone's matrix as its top three rows, so three vec4s a bone), and `skinning()`, the vertex's matrix:

```glsl
// es2_skinning(16) goes here
attribute highp vec3 a_Position;
uniform highp mat4 _MVP;

void main() { gl_Position = _MVP * skinning() * vec4(a_Position, 1.0); }
```

Each frame its material takes the palette, `set_vector4_array(ES2_BONES, es2_bone_rows(palette))`. WebGL 1 promises only 128 vertex uniform vectors, so `es2_most_bones(profile, others)` says how many bones fit beside a shader's other uniforms: 40 beside two matrices.

On desktop GL, shaders are GLSL 1.10, with the ES precision qualifiers defined away: a context of the core profile cannot run them. Ask GLFW, or whatever makes the window, for a compatibility context, which is its default.

## Why GLES2 and WebGL1 specifically?
Ubiquity. OpenGL ES 2.0 (2007) is supported by nearly every phone and set-top box from 2009 onward, and it’s closely based on desktop OpenGL 2.0 (2004), covering desktops and laptops from the mid-2000s. WebGL 1.0 (2011) is based on ES 2.0, so the differences are small and the same implementation reaches hardware-accelerated browsers from the early 2010s onward. Where there’s no GPU, or no access to one (VMs, for example), software implementations such as Mesa llvmpipe and SwiftShader provide ES 2.0. So this implementation runs, or can be made to run essentially anywhere.

The weakness of course is that it is a very old spec, so its feature set and resource limits are fairly restrictive. Those restrictions however just establish a floor. In the case of additional features, these are provided by OpenGL via extensions (float and depth textures, etc), and in the case of limits, the actual upper limits on a given device can be checked at runtime (max uniform vectors, max texture size, etc). To prevent exceeding limits, the library has the concept of "profiles". A profile lets you set limits ahead of time, so that if you exceed one, you'll see the problem on a development machine as an exception, rather than a graphical bug later down the road on a more restrictive end user device. The library provides a profile for ES 2's minimums, as well as WebGL 1's minimums, however its more practical to write your own profile to establish limits more inline with the hardware you're actually targeting. Extensions you simply have to be mindful of. If it's for some graphical effect, maybe provide an alternative implementation or disable it if the extension is not present. If it is absolutely necessary for the program to run, then detect it up front and give an error message explaining the missing requirement.
