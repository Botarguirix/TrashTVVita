// Sustituto propio de XNA 4.0: solo lo que usa el juego. Todo lo que toca pantalla, sonido o mandos pasa por Vita.Motor (src/rt/motor.cpp).
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.IO;
using System.Runtime.CompilerServices;
using Microsoft.Xna.Framework.Content;
using Microsoft.Xna.Framework.Graphics;
using Microsoft.Xna.Framework;
using Vita;

namespace Vita
{
    public static class Motor
    {
        const MethodImplOptions N = MethodImplOptions.InternalCall;
        [MethodImpl(N)] public static extern void Anota(string s);
        // archivos
        [MethodImpl(N)] public static extern byte[] Lee(string r);
        [MethodImpl(N)] public static extern void Guarda(string r, byte[] b);
        [MethodImpl(N)] public static extern bool Existe(string r);
        [MethodImpl(N)] public static extern void Borra(string r);
        [MethodImpl(N)] public static extern string[] Lista(string r);
        [MethodImpl(N)] public static extern string Texto(byte[] b, int i, int n);
        [MethodImpl(N)] public static extern byte[] Octetos(string s);
        // cuadro
        [MethodImpl(N)] public static extern int EmpiezaCuadro();   // pasos de logica que tocan; negativo: salir
        [MethodImpl(N)] public static extern void AcabaCuadro();
        [MethodImpl(N)] public static extern void EntreLogicaYDibujo();
        // mandos
        [MethodImpl(N)] public static extern int PadBotones(int p); // negativo: no conectado
        [MethodImpl(N)] public static extern float PadEje(int p, int e);  // 0-1 izquierda, 2-3 derecha, 4-5 gatillos
        [MethodImpl(N)] public static extern void PadVibra(int p, float a, float b);
        [MethodImpl(N)] public static extern uint Teclas(int palabra);
        [MethodImpl(N)] public static extern int Raton(int q);      // 0 x, 1 y, 2 botones, 3 rueda
        // imagen
        [MethodImpl(N)] public static extern int TexturaCarga(string r);
        [MethodImpl(N)] public static extern int TexturaNueva(int w, int h, bool lienzo, bool conserva, int fondo);
        [MethodImpl(N)] public static extern void TexturaSuelta(int t);
        [MethodImpl(N)] public static extern int TexturaMide(int t, bool alto);
        [MethodImpl(N)] public static extern void TexturaLee(int t, int x, int y, int w, int h, object datos, int desde);
        [MethodImpl(N)] public static extern void TexturaPon(int t, int x, int y, int w, int h, object datos, int desde);
        [MethodImpl(N)] public static extern void Lienzo(int t);    // 0: pantalla
        [MethodImpl(N)] public static extern void Limpia(uint c, int que, int plantilla);
        [MethodImpl(N)] public static extern void Ventana(int x, int y, int w, int h);
        [MethodImpl(N)] public static extern void Unidad(int i, int t);
        [MethodImpl(N)] public static extern void Muestreo(int i, int m);
        [MethodImpl(N)] public static extern void Cuadro(int lote, int t, float x, float y, float w, float h, float sx, float sy, float sw, float sh, uint c, float giro, float ox, float oy, int fx);
        [MethodImpl(N)] public static extern int LoteNuevo();
        [MethodImpl(N)] public static extern void LoteSuelta(int lote);
        [MethodImpl(N)] public static extern void LoteEmpieza(int lote);
        [MethodImpl(N)] public static extern void LoteAcaba(int lote, int mezcla, int muestreo, int plantilla, int refer, int efecto);
        [MethodImpl(N)] public static extern int EfectoNuevo(string nombre);
        [MethodImpl(N)] public static extern void EfectoSuelta(int e);
        [MethodImpl(N)] public static extern int EfectoParam(int e, string nombre);
        [MethodImpl(N)] public static extern void Param(int e, int p, int i, float v);
        [MethodImpl(N)] public static extern void ParamLista(int e, int p, object lista, int n);
        [MethodImpl(N)] public static extern void ParamTextura(int e, int p, int t);
        [MethodImpl(N)] public static extern int LetraCarga(string r);
        [MethodImpl(N)] public static extern int LetraAlto(int f);
        [MethodImpl(N)] public static extern float LetraMide(int f, string s, int alto, bool y);
        [MethodImpl(N)] public static extern void LetraPinta(int lote, int f, string s, int alto, float x, float y, uint c, float giro, float ox, float oy, float ex, float ey);
        // sonido
        [MethodImpl(N)] public static extern void SonidoAbre(string xgs);
        [MethodImpl(N)] public static extern void SonidoBanco(string xsb, string xwb);
        [MethodImpl(N)] public static extern void SonidoCuadro();
        [MethodImpl(N)] public static extern void SonidoVariable(string n, float v);
        [MethodImpl(N)] public static extern int CategoriaDe(string n);
        [MethodImpl(N)] public static extern void Categoria(int c, int que, float v);   // 0 parar, 1 pausa, 2 seguir, 3 volumen, 4 parar ya
        [MethodImpl(N)] public static extern int CueNuevo(string n);
        [MethodImpl(N)] public static extern void CueSuelta(int c);
        [MethodImpl(N)] public static extern int CueEstado(int c);  // 0 listo, 1 sonando, 2 parando, 3 parado
        [MethodImpl(N)] public static extern void CueToca(int c);
        [MethodImpl(N)] public static extern void CuePara(int c, bool ya);
        [MethodImpl(N)] public static extern void CueVariable(int c, string n, float v);
        [MethodImpl(N)] public static extern void Cue3D(int c, float ex, float ey, float ez, float ox, float oy, float oz);
        // video
        [MethodImpl(N)] public static extern int VideoCarga(string r);
        [MethodImpl(N)] public static extern void VideoToca(int v);
        [MethodImpl(N)] public static extern int VideoTextura(int v);
    }
}
namespace Microsoft.Xna.Framework
{
    public enum PlayerIndex { One, Two, Three, Four }
    public static class MathHelper
    {
        public const float Pi = 3.14159274f;
        public static float Clamp(float v, float a, float b) { v = v > b ? b : v; return v < a ? a : v; }
        public static float Max(float a, float b) { return Math.Max(a, b); }
        public static float Min(float a, float b) { return Math.Min(a, b); }
        public static float Lerp(float a, float b, float t) { return a + (b - a) * t; }
    }
    public struct Point : IEquatable<Point>
    {
        public int X, Y;
        public Point(int x, int y) { X = x; Y = y; }
        public bool Equals(Point o) { return X == o.X && Y == o.Y; }
        public override bool Equals(object o) { return o is Point && Equals((Point)o); }
        public override int GetHashCode() { return X + Y; }
        public static bool operator ==(Point a, Point b) { return a.X == b.X && a.Y == b.Y; }
        public static bool operator !=(Point a, Point b) { return !(a == b); }
    }
    public struct Rectangle : IEquatable<Rectangle>
    {
        public int X, Y, Width, Height;
        public Rectangle(int x, int y, int w, int h) { X = x; Y = y; Width = w; Height = h; }
        public static Rectangle Empty { get { return new Rectangle(); } }
        public int Left { get { return X; } }
        public int Right { get { return X + Width; } }
        public int Top { get { return Y; } }
        public int Bottom { get { return Y + Height; } }
        public bool Contains(Point p) { return X <= p.X && p.X < X + Width && Y <= p.Y && p.Y < Y + Height; }
        public bool Equals(Rectangle o) { return X == o.X && Y == o.Y && Width == o.Width && Height == o.Height; }
        public override bool Equals(object o) { return o is Rectangle && Equals((Rectangle)o); }
        public override int GetHashCode() { return X + Y + Width + Height; }
        public static bool operator ==(Rectangle a, Rectangle b) { return a.Equals(b); }
        public static bool operator !=(Rectangle a, Rectangle b) { return !a.Equals(b); }
    }
    public struct Vector2 : IEquatable<Vector2>
    {
        public float X, Y;
        public Vector2(float x, float y) { X = x; Y = y; }
        public Vector2(float v) { X = v; Y = v; }
        public static Vector2 Zero { get { return new Vector2(); } }
        public static Vector2 One { get { return new Vector2(1f, 1f); } }
        public float Length() { return (float)Math.Sqrt(X * X + Y * Y); }
        public void Normalize() { float n = 1f / (float)Math.Sqrt(X * X + Y * Y); X *= n; Y *= n; }
        public bool Equals(Vector2 o) { return X == o.X && Y == o.Y; }
        public override bool Equals(object o) { return o is Vector2 && Equals((Vector2)o); }
        public override int GetHashCode() { return X.GetHashCode() + Y.GetHashCode(); }
        public override string ToString() { return "{X:" + X.ToString() + " Y:" + Y.ToString() + "}"; }
        public static bool operator ==(Vector2 a, Vector2 b) { return a.X == b.X && a.Y == b.Y; }
        public static bool operator !=(Vector2 a, Vector2 b) { return a.X != b.X || a.Y != b.Y; }
        public static Vector2 operator +(Vector2 a, Vector2 b) { a.X += b.X; a.Y += b.Y; return a; }
        public static Vector2 operator -(Vector2 a, Vector2 b) { a.X -= b.X; a.Y -= b.Y; return a; }
        public static Vector2 operator -(Vector2 a) { a.X = -a.X; a.Y = -a.Y; return a; }
        public static Vector2 operator *(Vector2 a, Vector2 b) { a.X *= b.X; a.Y *= b.Y; return a; }
        public static Vector2 operator *(Vector2 a, float f) { a.X *= f; a.Y *= f; return a; }
        public static Vector2 operator *(float f, Vector2 a) { a.X *= f; a.Y *= f; return a; }
        public static Vector2 operator /(Vector2 a, Vector2 b) { a.X /= b.X; a.Y /= b.Y; return a; }
        public static Vector2 operator /(Vector2 a, float d) { float f = 1f / d; a.X *= f; a.Y *= f; return a; }
    }
    public struct Vector3 { public float X, Y, Z; public Vector3(float x, float y, float z) { X = x; Y = y; Z = z; } }
    public struct Vector4 { public float X, Y, Z, W; public Vector4(float x, float y, float z, float w) { X = x; Y = y; Z = z; W = w; } }
    public struct Matrix { public static Matrix CreateOrthographicOffCenter(float a, float b, float c, float d, float e, float f) { return new Matrix(); } }
    public partial struct Color : IEquatable<Color>
    {
        uint v;  // R en el octeto bajo
        internal Color(uint x) { v = x; }
        static uint Oct(int x) { return x < 0 ? 0u : x > 255 ? 255u : (uint)x; }
        static uint Oct(float f)
        {
            f *= 255f;
            if (Single.IsNaN(f) || f <= 0f) return 0u;
            if (f >= 255f) return 255u;
            return (uint)Math.Round((double)f);
        }
        public Color(int r, int g, int b) { v = Oct(r) | Oct(g) << 8 | Oct(b) << 16 | 0xff000000u; }
        public Color(int r, int g, int b, int a) { v = Oct(r) | Oct(g) << 8 | Oct(b) << 16 | Oct(a) << 24; }
        public Color(float r, float g, float b) { v = Oct(r) | Oct(g) << 8 | Oct(b) << 16 | 0xff000000u; }
        public Color(float r, float g, float b, float a) { v = Oct(r) | Oct(g) << 8 | Oct(b) << 16 | Oct(a) << 24; }
        public uint PackedValue { get { return v; } set { v = value; } }
        public byte R { get { return (byte)v; } set { v = (v & 0xffffff00u) | value; } }
        public byte G { get { return (byte)(v >> 8); } set { v = (v & 0xffff00ffu) | (uint)value << 8; } }
        public byte B { get { return (byte)(v >> 16); } set { v = (v & 0xff00ffffu) | (uint)value << 16; } }
        public byte A { get { return (byte)(v >> 24); } set { v = (v & 0x00ffffffu) | (uint)value << 24; } }
        public bool Equals(Color o) { return v == o.v; }
        public override bool Equals(object o) { return o is Color && v == ((Color)o).v; }
        public override int GetHashCode() { return (int)v; }
        public static bool operator ==(Color a, Color b) { return a.v == b.v; }
        public static bool operator !=(Color a, Color b) { return a.v != b.v; }
        public static Color operator *(Color c, float f)
        {
            f *= 65536f;
            uint s = f < 0f ? 0u : f > 16777215f ? 16777215u : (uint)f;
            uint r = (c.v & 255) * s >> 16, g = (c.v >> 8 & 255) * s >> 16, b = (c.v >> 16 & 255) * s >> 16, a = (c.v >> 24) * s >> 16;
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            if (a > 255) a = 255;
            return new Color(r | g << 8 | b << 16 | a << 24);
        }
    }

    public class GameTime
    {
        internal TimeSpan total, paso;
        public GameTime() { }
        public TimeSpan TotalGameTime { get { return total; } }
        public TimeSpan ElapsedGameTime { get { return paso; } }
    }
    public interface IGameComponent { void Initialize(); }
    public interface IUpdateable { bool Enabled { get; } int UpdateOrder { get; } void Update(GameTime t); }
    public interface IDrawable { bool Visible { get; } int DrawOrder { get; } void Draw(GameTime t); }
    public class GameServiceContainer : IServiceProvider { public object GetService(Type t) { return null; } }
    public class GameWindow { public string Title { get { return ""; } set { } } public IntPtr Handle { get { return IntPtr.Zero; } } }
    public sealed class GameComponentCollection : Collection<IGameComponent>
    {
        internal Game juego;
        protected override void InsertItem(int i, IGameComponent c) { base.InsertItem(i, c); juego.Anadido(c); }
        protected override void RemoveItem(int i) { IGameComponent c = this[i]; base.RemoveItem(i); juego.Quitado(c); }
    }
    public class GameComponent : IGameComponent, IUpdateable, IDisposable
    {
        Game g;
        public GameComponent(Game x) { g = x; }
        public Game Game { get { return g; } }
        public bool Enabled { get { return true; } }
        public int UpdateOrder { get { return 0; } }
        public virtual void Initialize() { }
        public virtual void Update(GameTime t) { }
        public void Dispose() { Dispose(true); }
        protected virtual void Dispose(bool d) { }
    }
    public class DrawableGameComponent : GameComponent, IDrawable
    {
        bool hecho;
        public DrawableGameComponent(Game x) : base(x) { }
        public GraphicsDevice GraphicsDevice { get { return Game.GraphicsDevice; } }
        public bool Visible { get { return true; } }
        public int DrawOrder { get { return 0; } }
        public override void Initialize() { base.Initialize(); if (!hecho) { hecho = true; LoadContent(); } }
        protected virtual void LoadContent() { }
        protected virtual void UnloadContent() { }
        public virtual void Draw(GameTime t) { }
        protected override void Dispose(bool d) { if (d) UnloadContent(); }
    }
    public class GraphicsDeviceManager
    {
        GraphicsDevice d; int w = 800, h = 480;
        public GraphicsDeviceManager(Game g) { g.gestor = this; }
        public int PreferredBackBufferWidth { get { return w; } set { w = value; } }
        public int PreferredBackBufferHeight { get { return h; } set { h = value; } }
        public bool IsFullScreen { get { return true; } set { } }
        public bool SynchronizeWithVerticalRetrace { get { return true; } set { } }
        public DepthFormat PreferredDepthStencilFormat { get { return DepthFormat.Depth24Stencil8; } set { } }
        public GraphicsDevice GraphicsDevice { get { return d; } }
        internal void Crea() { if (d == null) d = new GraphicsDevice(); ApplyChanges(); }
        public void ApplyChanges() { if (d != null) d.Tamano(w, h); }
    }
    public class Game : IDisposable
    {
        internal static Game actual;
        internal GraphicsDeviceManager gestor;
        GameServiceContainer servicios = new GameServiceContainer();
        GameComponentCollection piezas = new GameComponentCollection();
        List<IUpdateable> pasan = new List<IUpdateable>(), pasanAhora = new List<IUpdateable>();
        List<IDrawable> pintan = new List<IDrawable>(), pintanAhora = new List<IDrawable>();
        List<IGameComponent> porIniciar = new List<IGameComponent>();
        ContentManager contenido; GameWindow ventana = new GameWindow();
        bool enMarcha, salir;
        GameTime reloj = new GameTime();
        static readonly TimeSpan Paso = TimeSpan.FromTicks(166667);
        public event EventHandler<EventArgs> Exiting;
        public Game() { actual = this; piezas.juego = this; contenido = new ContentManager(servicios, ""); }
        public GameServiceContainer Services { get { return servicios; } }
        public GameComponentCollection Components { get { return piezas; } }
        public ContentManager Content { get { return contenido; } set { contenido = value; } }
        public GameWindow Window { get { return ventana; } }
        public GraphicsDevice GraphicsDevice { get { return gestor.GraphicsDevice; } }
        public bool IsActive { get { return true; } }
        public bool IsFixedTimeStep { get { return true; } set { } }
        internal void Anadido(IGameComponent c)
        {
            if (enMarcha) c.Initialize(); else porIniciar.Add(c);
            IUpdateable u = c as IUpdateable;
            if (u != null) { int i = pasan.Count; while (i > 0 && pasan[i - 1].UpdateOrder > u.UpdateOrder) i--; pasan.Insert(i, u); }
            IDrawable d = c as IDrawable;
            if (d != null) { int i = pintan.Count; while (i > 0 && pintan[i - 1].DrawOrder > d.DrawOrder) i--; pintan.Insert(i, d); }
        }
        internal void Quitado(IGameComponent c)
        {
            if (!enMarcha) porIniciar.Remove(c);
            IUpdateable u = c as IUpdateable; if (u != null) pasan.Remove(u);
            IDrawable d = c as IDrawable; if (d != null) pintan.Remove(d);
        }
        protected virtual void Initialize()
        {
            while (porIniciar.Count != 0) { porIniciar[0].Initialize(); porIniciar.RemoveAt(0); }
            LoadContent();
        }
        protected virtual void LoadContent() { }
        protected virtual void UnloadContent() { }
        protected virtual void Update(GameTime t)
        {
            pasanAhora.Clear();
            for (int i = 0; i < pasan.Count; i++) pasanAhora.Add(pasan[i]);
            for (int i = 0; i < pasanAhora.Count; i++) if (pasanAhora[i].Enabled) pasanAhora[i].Update(t);
            pasanAhora.Clear();
        }
        protected virtual void Draw(GameTime t)
        {
            pintanAhora.Clear();
            for (int i = 0; i < pintan.Count; i++) pintanAhora.Add(pintan[i]);
            for (int i = 0; i < pintanAhora.Count; i++) if (pintanAhora[i].Visible) pintanAhora[i].Draw(t);
            pintanAhora.Clear();
        }
        public void ResetElapsedTime() { }
        public void Exit() { salir = true; }
        public void Run()
        {
            gestor.Crea();
            Initialize();
            enMarcha = true;
            reloj.paso = TimeSpan.Zero;
            Update(reloj);
            while (!salir)
            {
                int n = Motor.EmpiezaCuadro();
                if (n < 0) break;
                reloj.paso = Paso;
                for (; n > 0 && !salir; n--) { Update(reloj); reloj.total = reloj.total + Paso; }
                if (salir) break;
                Motor.EntreLogicaYDibujo();
                Draw(reloj);
                GraphicsDevice.SetRenderTarget(null);
                Motor.AcabaCuadro();
            }
            if (Exiting != null) Exiting(this, EventArgs.Empty);
            UnloadContent();
        }
        public void Dispose() { }
    }
}
namespace Microsoft.Xna.Framework.Content
{
    public class ContentLoadException : Exception { public ContentLoadException(string m) : base(m) { } }
    public class ContentManager : IDisposable
    {
        string raiz; Dictionary<string, object> hechos = new Dictionary<string, object>();
        public ContentManager(IServiceProvider s, string r) { raiz = r; }
        public string RootDirectory { get { return raiz; } set { raiz = value; } }
        public T Load<T>(string nombre)
        {
            string k = nombre.ToLowerInvariant();
            object o;
            if (!hechos.TryGetValue(k, out o))
            {
                string r = raiz + "/" + nombre;
                Type t = typeof(T);
                if (t == typeof(Texture2D)) { int id = Motor.TexturaCarga(r); if (id != 0) o = new Texture2D(id); }
                else if (t == typeof(Effect)) { int id = Motor.EfectoNuevo(r); if (id != 0) o = new Effect(id); }
                else if (t == typeof(SpriteFont)) { int id = Motor.LetraCarga(r); if (id != 0) o = new SpriteFont(id); }
                else if (t == typeof(Media.Video)) o = new Media.Video(Motor.VideoCarga(r));
                if (o == null) throw new ContentLoadException(r);
                hechos[k] = o;
            }
            return (T)o;
        }
        public virtual void Unload()
        {
            for (int i = 0; i < hechos.Count; i++) { IDisposable d = hechos.Valor(i) as IDisposable; if (d != null) d.Dispose(); }
            hechos.Clear();
        }
        public void Dispose() { Unload(); }
    }
}
namespace Microsoft.Xna.Framework.Graphics
{
    public enum Blend { One, Zero, SourceColor, InverseSourceColor, SourceAlpha, InverseSourceAlpha, DestinationColor, InverseDestinationColor, DestinationAlpha, InverseDestinationAlpha, BlendFactor, InverseBlendFactor, SourceAlphaSaturation }
    public enum BlendFunction { Add, Subtract, ReverseSubtract, Min, Max }
    public enum ClearOptions { Target = 1, DepthBuffer = 2, Stencil = 4 }
    public enum CompareFunction { Always, Never, Less, LessEqual, Equal, GreaterEqual, Greater, NotEqual }
    public enum StencilOperation { Keep, Zero, Replace, Increment, Decrement, IncrementSaturation, DecrementSaturation, Invert }
    public enum DepthFormat { None, Depth16, Depth24, Depth24Stencil8 }
    public enum SurfaceFormat { Color }
    public enum RenderTargetUsage { DiscardContents, PreserveContents, PlatformContents }
    public enum SpriteEffects { None, FlipHorizontally, FlipVertically }
    public enum SpriteSortMode { Deferred, Immediate, Texture, BackToFront, FrontToBack }

    public abstract class GraphicsResource : IDisposable { public void Dispose() { Dispose(true); } protected virtual void Dispose(bool d) { } }
    public class BlendState : GraphicsResource
    {
        int sc, dc, fc, sa, da, fa;
        public BlendState() { sc = 0; dc = 1; sa = 0; da = 1; }
        BlendState(int s, int d) { sc = s; dc = d; sa = s; da = d; }
        public static readonly BlendState Opaque = new BlendState(0, 1), AlphaBlend = new BlendState(0, 5), Additive = new BlendState(4, 0), NonPremultiplied = new BlendState(4, 5);
        public Blend ColorSourceBlend { set { sc = (int)value; } }
        public Blend ColorDestinationBlend { set { dc = (int)value; } }
        public BlendFunction ColorBlendFunction { set { fc = (int)value; } }
        public Blend AlphaSourceBlend { set { sa = (int)value; } }
        public Blend AlphaDestinationBlend { set { da = (int)value; } }
        internal int Junto { get { return sc | dc << 4 | fc << 8 | sa << 12 | da << 16 | fa << 20; } }
    }
    public class DepthStencilState : GraphicsResource
    {
        bool activo; int f, p, r;
        public static readonly DepthStencilState Default = new DepthStencilState(), None = new DepthStencilState();
        public bool StencilEnable { set { activo = value; } }
        public bool DepthBufferEnable { set { } }
        public CompareFunction StencilFunction { set { f = (int)value; } }
        public StencilOperation StencilPass { set { p = (int)value; } }
        public int ReferenceStencil { get { return r; } set { r = value; } }
        internal int Junto { get { return activo ? 1 | f << 4 | p << 8 : 0; } }
    }
    public class RasterizerState : GraphicsResource { public static readonly RasterizerState CullNone = new RasterizerState(); }
    public class SamplerState : GraphicsResource
    {
        internal int m;  // 1: suave, 2: repite
        SamplerState(int x) { m = x; }
        public static readonly SamplerState PointClamp = new SamplerState(0), LinearClamp = new SamplerState(1), PointWrap = new SamplerState(2), LinearWrap = new SamplerState(3), AnisotropicWrap = new SamplerState(3);
    }
    public sealed class SamplerStateCollection { public SamplerState this[int i] { set { Motor.Muestreo(i, value.m); } } }
    public sealed class TextureCollection { Texture[] t = new Texture[16]; public Texture this[int i] { get { return t[i]; } set { t[i] = value; Motor.Unidad(i, value == null ? 0 : value.id); } } }

    public abstract class Texture : GraphicsResource
    {
        internal int id;  // la limpieza de memoria tambien suelta la imagen cuando nadie la nombra (nucleo.cpp)
        protected override void Dispose(bool d) { if (id != 0) { Motor.TexturaSuelta(id); id = 0; } }
    }
    public class Texture2D : Texture
    {
        internal int w, h;
        internal Texture2D(int i) { id = i; w = Motor.TexturaMide(i, false); h = Motor.TexturaMide(i, true); }
        public Texture2D(GraphicsDevice g, int an, int al) { w = an; h = al; id = Motor.TexturaNueva(an, al, false, false, 0); }
        public int Width { get { return w; } }
        public int Height { get { return h; } }
        public void GetData<T>(T[] d) where T : struct { Motor.TexturaLee(id, 0, 0, w, h, d, 0); }
        public void SetData<T>(T[] d) where T : struct { Motor.TexturaPon(id, 0, 0, w, h, d, 0); }
        public void GetData<T>(int nivel, Rectangle? r, T[] d, int i, int n) where T : struct
        {
            Rectangle q = r.HasValue ? r.Value : new Rectangle(0, 0, w, h);
            Mira(q, d.Length, i, n);
            Motor.TexturaLee(id, q.X, q.Y, q.Width, q.Height, d, i);
        }
        public void SetData<T>(int nivel, Rectangle? r, T[] d, int i, int n) where T : struct
        {
            Rectangle q = r.HasValue ? r.Value : new Rectangle(0, 0, w, h);
            Mira(q, d.Length, i, n);
            Motor.TexturaPon(id, q.X, q.Y, q.Width, q.Height, d, i);
        }
        void Mira(Rectangle q, int largo, int i, int n)
        {
            if (q.X < 0 || q.Y < 0 || q.Width <= 0 || q.Height <= 0 || q.Right > w || q.Bottom > h) throw new ArgumentException("rect");
            if (i < 0 || i + n > largo || n != q.Width * q.Height) throw new ArgumentException("elementCount");
        }
        public void SaveAsPng(Stream s, int an, int al) { }
    }
    public class RenderTarget2D : Texture2D
    {
        public RenderTarget2D(GraphicsDevice g, int an, int al) : this(g, an, al, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.DiscardContents) { }
        public RenderTarget2D(GraphicsDevice g, int an, int al, bool mip, SurfaceFormat f, DepthFormat z, int m, RenderTargetUsage u) : base(Motor.TexturaNueva(an, al, true, u == RenderTargetUsage.PreserveContents, (int)z)) { }
    }
    public class PresentationParameters { internal int w, h; public int BackBufferWidth { get { return w; } } public int BackBufferHeight { get { return h; } } }
    public struct Viewport
    {
        int x, y, w, h;
        internal Viewport(int a, int b) { x = 0; y = 0; w = a; h = b; }
        public int X { get { return x; } set { x = value; } }
        public int Y { get { return y; } set { y = value; } }
        public int Width { get { return w; } set { w = value; } }
        public int Height { get { return h; } set { h = value; } }
    }
    public class GraphicsDevice
    {
        PresentationParameters pp = new PresentationParameters();
        TextureCollection texturas = new TextureCollection(); SamplerStateCollection muestras = new SamplerStateCollection();
        Viewport v; internal int refer;
        public event EventHandler<EventArgs> DeviceReset;
        internal GraphicsDevice() { }
        internal void Tamano(int w, int h)
        {
            bool cambia = pp.w != 0 && (pp.w != w || pp.h != h);
            pp.w = w; pp.h = h; v = new Viewport(w, h);
            Motor.Ventana(0, 0, w, h);
            if (cambia && DeviceReset != null) DeviceReset(this, EventArgs.Empty);
        }
        public PresentationParameters PresentationParameters { get { return pp; } }
        public Viewport Viewport { get { return v; } set { v = value; } }
        public TextureCollection Textures { get { return texturas; } }
        public SamplerStateCollection SamplerStates { get { return muestras; } }
        public int ReferenceStencil { set { refer = value; } }
        public DepthStencilState DepthStencilState { set { if (value != null) refer = value.ReferenceStencil; } }
        public void SetRenderTarget(RenderTarget2D r)
        {
            if (r == null) { Motor.Lienzo(0); v = new Viewport(pp.w, pp.h); }
            else { Motor.Lienzo(r.id); v = new Viewport(r.w, r.h); }
        }
        public void Clear(Color c) { Motor.Limpia(c.PackedValue, 7, 0); }
        public void Clear(ClearOptions o, Color c, float z, int s) { Motor.Limpia(c.PackedValue, (int)o, s); }
        public void GetBackBufferData<T>(T[] d) where T : struct { Motor.TexturaLee(0, 0, 0, pp.w, pp.h, d, 0); }
    }
    public class EffectTechnique { }
    public class EffectTechniqueCollection { static readonly EffectTechnique unica = new EffectTechnique(); public EffectTechnique this[string n] { get { return unica; } } }
    public class EffectParameter
    {
        int e, p;
        internal EffectParameter(int a, int b) { e = a; p = b; }
        public void SetValue(float v) { Motor.Param(e, p, 0, v); }
        public void SetValue(int v) { Motor.Param(e, p, 0, v); }
        public void SetValue(bool v) { Motor.Param(e, p, 0, v ? 1f : 0f); }
        public void SetValue(Vector2 v) { Motor.Param(e, p, 0, v.X); Motor.Param(e, p, 1, v.Y); }
        public void SetValue(Vector3 v) { Motor.Param(e, p, 0, v.X); Motor.Param(e, p, 1, v.Y); Motor.Param(e, p, 2, v.Z); }
        public void SetValue(Vector4 v) { Motor.Param(e, p, 0, v.X); Motor.Param(e, p, 1, v.Y); Motor.Param(e, p, 2, v.Z); Motor.Param(e, p, 3, v.W); }
        public void SetValue(float[] v) { Motor.ParamLista(e, p, v, v.Length); }
        public void SetValue(Vector2[] v) { Motor.ParamLista(e, p, v, v.Length * 2); }
        public void SetValue(Texture t) { Motor.ParamTextura(e, p, t == null ? 0 : t.id); }
    }
    public class EffectParameterCollection
    {
        int e; Dictionary<string, EffectParameter> d = new Dictionary<string, EffectParameter>();
        internal EffectParameterCollection(int x) { e = x; }
        public EffectParameter this[string n]
        {
            get
            {
                EffectParameter p;
                if (!d.TryGetValue(n, out p)) { int i = Motor.EfectoParam(e, n); if (i >= 0) p = new EffectParameter(e, i); d.Add(n, p); }
                return p;
            }
        }
    }
    public class Effect : GraphicsResource
    {
        internal int id; EffectParameterCollection pars; EffectTechniqueCollection tec = new EffectTechniqueCollection();
        internal Effect(int i) { id = i; pars = new EffectParameterCollection(i); }
        public EffectParameterCollection Parameters { get { return pars; } }
        public EffectTechniqueCollection Techniques { get { return tec; } }
        public EffectTechnique CurrentTechnique { set { } }
        protected override void Dispose(bool d) { if (id != 0) { Motor.EfectoSuelta(id); id = 0; } }
    }
    public class AlphaTestEffect : Effect { public AlphaTestEffect(GraphicsDevice g) : base(0) { } }
    public sealed class SpriteFont
    {
        internal int id, alto;
        internal SpriteFont(int i) { id = i; alto = Motor.LetraAlto(i); }
        public int LineSpacing { get { return alto; } set { alto = value; } }
        public Vector2 MeasureString(string s)
        {
            if (s == null) throw new ArgumentNullException("text");
            return new Vector2(Motor.LetraMide(id, s, alto, false), Motor.LetraMide(id, s, alto, true));
        }
    }
    public class SpriteBatch : GraphicsResource
    {
        GraphicsDevice g; int lote; bool abierto; BlendState b; SamplerState s; DepthStencilState z; Effect e;
        public SpriteBatch(GraphicsDevice d) { g = d; lote = Motor.LoteNuevo(); }
        protected override void Dispose(bool d) { if (lote != 0) { Motor.LoteSuelta(lote); lote = 0; } }
        public void Begin() { Begin(0, null, null, null, null, null); }
        public void Begin(SpriteSortMode m, BlendState bs) { Begin(m, bs, null, null, null, null); }
        public void Begin(SpriteSortMode m, BlendState bs, SamplerState ss, DepthStencilState ds, RasterizerState rs) { Begin(m, bs, ss, ds, rs, null); }
        public void Begin(SpriteSortMode m, BlendState bs, SamplerState ss, DepthStencilState ds, RasterizerState rs, Effect ef)
        {
            if (abierto) throw new InvalidOperationException("Begin cannot be called again until End has been successfully called.");
            abierto = true;
            b = bs == null ? BlendState.AlphaBlend : bs; s = ss == null ? SamplerState.LinearClamp : ss; z = ds; e = ef;
            Motor.LoteEmpieza(lote);
        }
        public void End()
        {
            if (!abierto) throw new InvalidOperationException("Begin must be called successfully before End can be called.");
            abierto = false;
            if (z != null) g.refer = z.ReferenceStencil;
            Motor.LoteAcaba(lote, b.Junto, s.m, z == null ? 0 : z.Junto, g.refer, e == null ? 0 : e.id);
        }
        void Pon(Texture2D t, float x, float y, float w, float h, float ex, float ey, Rectangle? r, uint c, float a, Vector2 o, int fx)
        {
            if (t == null) throw new ArgumentNullException("texture");
            if (!abierto) throw new InvalidOperationException("Begin must be called successfully before a Draw can be called.");
            float sx = 0f, sy = 0f, sw = t.w, sh = t.h;
            if (r.HasValue) { Rectangle q = r.Value; sx = q.X; sy = q.Y; sw = q.Width; sh = q.Height; }
            if (ex != 0f || ey != 0f) { w = sw * ex; h = sh * ey; }
            else if (w == Escalado) { w = 0f; h = 0f; }
            Motor.Cuadro(lote, t.id, x, y, w, h, sx, sy, sw, sh, c, a, sw == 0f ? 0f : o.X / sw, sh == 0f ? 0f : o.Y / sh, fx);
        }
        const float Escalado = -1e30f;
        public void Draw(Texture2D t, Vector2 p, Color c) { Pon(t, p.X, p.Y, Escalado, 0f, 1f, 1f, null, c.PackedValue, 0f, new Vector2(), 0); }
        public void Draw(Texture2D t, Vector2 p, Rectangle? r, Color c) { Pon(t, p.X, p.Y, Escalado, 0f, 1f, 1f, r, c.PackedValue, 0f, new Vector2(), 0); }
        public void Draw(Texture2D t, Vector2 p, Rectangle? r, Color c, float a, Vector2 o, float k, SpriteEffects fx, float z) { Pon(t, p.X, p.Y, Escalado, 0f, k, k, r, c.PackedValue, a, o, (int)fx); }
        public void Draw(Texture2D t, Vector2 p, Rectangle? r, Color c, float a, Vector2 o, Vector2 k, SpriteEffects fx, float z) { Pon(t, p.X, p.Y, Escalado, 0f, k.X, k.Y, r, c.PackedValue, a, o, (int)fx); }
        public void Draw(Texture2D t, Rectangle d, Color c) { Pon(t, d.X, d.Y, d.Width, d.Height, 0f, 0f, null, c.PackedValue, 0f, new Vector2(), 0); }
        public void Draw(Texture2D t, Rectangle d, Rectangle? r, Color c) { Pon(t, d.X, d.Y, d.Width, d.Height, 0f, 0f, r, c.PackedValue, 0f, new Vector2(), 0); }
        public void Draw(Texture2D t, Rectangle d, Rectangle? r, Color c, float a, Vector2 o, SpriteEffects fx, float z) { Pon(t, d.X, d.Y, d.Width, d.Height, 0f, 0f, r, c.PackedValue, a, o, (int)fx); }
        public void DrawString(SpriteFont f, string x, Vector2 p, Color c) { DrawString(f, x, p, c, 0f, new Vector2(), 1f, SpriteEffects.None, 0f); }
        public void DrawString(SpriteFont f, string x, Vector2 p, Color c, float a, Vector2 o, float k, SpriteEffects fx, float z)
        {
            if (f == null) throw new ArgumentNullException("spriteFont");
            if (x == null) throw new ArgumentNullException("text");
            if (!abierto) throw new InvalidOperationException("Begin must be called successfully before a Draw can be called.");
            Motor.LetraPinta(lote, f.id, x, f.alto, p.X, p.Y, c.PackedValue, a, o.X, o.Y, k, k);
        }
    }
}
namespace Microsoft.Xna.Framework.Input
{
    public enum ButtonState { Released, Pressed }
    public enum Buttons  // el juego los ensena por su nombre: van con el de la Vita
    {
        DPadUp = 1, DPadDown = 2, DPadLeft = 4, DPadRight = 8, START = 0x10, SELECT = 0x20, LeftStick = 0x40, RightStick = 0x80, L = 0x100, R = 0x200, BigButton = 0x800,
        CROSS = 0x1000, CIRCLE = 0x2000, SQUARE = 0x4000, TRIANGLE = 0x8000, LeftThumbstickLeft = 0x200000, RightTrigger = 0x400000, LeftTrigger = 0x800000,
        RightThumbstickUp = 0x1000000, RightThumbstickDown = 0x2000000, RightThumbstickRight = 0x4000000, RightThumbstickLeft = 0x8000000,
        LeftThumbstickUp = 0x10000000, LeftThumbstickDown = 0x20000000, LeftThumbstickRight = 0x40000000
    }
    public struct GamePadButtons
    {
        internal int b;
        ButtonState E(int m) { return (b & m) != 0 ? ButtonState.Pressed : ButtonState.Released; }
        public ButtonState A { get { return E(0x1000); } }
        public ButtonState B { get { return E(0x2000); } }
        public ButtonState X { get { return E(0x4000); } }
        public ButtonState Y { get { return E(0x8000); } }
        public ButtonState Start { get { return E(0x10); } }
        public ButtonState Back { get { return E(0x20); } }
        public ButtonState LeftShoulder { get { return E(0x100); } }
        public ButtonState RightShoulder { get { return E(0x200); } }
        public override bool Equals(object o) { return o is GamePadButtons && ((GamePadButtons)o).b == b; }
        public override int GetHashCode() { return b; }
        public static bool operator ==(GamePadButtons a, GamePadButtons c) { return a.b == c.b; }
        public static bool operator !=(GamePadButtons a, GamePadButtons c) { return a.b != c.b; }
    }
    public struct GamePadThumbSticks { internal float x, y; public Vector2 Left { get { return new Vector2(x, y); } } }
    public struct GamePadTriggers { internal float r; public float Right { get { return r; } } }
    public struct GamePadState
    {
        bool con; int todo; GamePadButtons b; GamePadThumbSticks p; GamePadTriggers t;
        internal GamePadState(int i)
        {
            int k = Motor.PadBotones(i);
            con = k >= 0; todo = 0; b = new GamePadButtons(); p = new GamePadThumbSticks(); t = new GamePadTriggers();
            if (!con) return;
            p.x = Motor.PadEje(i, 0); p.y = Motor.PadEje(i, 1); t.r = Motor.PadEje(i, 5);
            b.b = k & 0xfbf0;  // la cruceta va aparte
            if (p.x < 0f) k |= 0x200000;
            if (p.x > 0f) k |= 0x40000000;
            if (p.y < 0f) k |= 0x20000000;
            if (p.y > 0f) k |= 0x10000000;
            if (t.r > 0f) k |= 0x400000;
            if (Motor.PadEje(i, 4) > 0f) k |= 0x800000;
            todo = k;
        }
        public bool IsConnected { get { return con; } }
        public GamePadButtons Buttons { get { return b; } }
        public GamePadThumbSticks ThumbSticks { get { return p; } }
        public GamePadTriggers Triggers { get { return t; } }
        public bool IsButtonDown(Buttons q) { return (todo & (int)q) == (int)q; }
        public bool IsButtonUp(Buttons q) { return (todo & (int)q) != (int)q; }
    }
    public static class GamePad
    {
        public static GamePadState GetState(PlayerIndex i) { return new GamePadState((int)i); }
        public static bool SetVibration(PlayerIndex i, float a, float b) { Motor.PadVibra((int)i, a, b); return true; }
    }
    public enum Keys
    {
        None = 0, Back = 8, Tab = 9, Enter = 13, Pause = 19, CapsLock = 20, Kana = 21, Kanji = 25, Escape = 27, ImeConvert = 28, ImeNoConvert = 29, Space = 32, PageUp = 33, PageDown = 34, End = 35, Home = 36,
        Left = 37, Up = 38, Right = 39, Down = 40, Select = 41, Print = 42, Execute = 43, PrintScreen = 44, Insert = 45, Delete = 46, Help = 47,
        D0 = 48, D1, D2, D3, D4, D5, D6, D7, D8, D9, A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, LeftWindows = 91, RightWindows = 92, Apps = 93, Sleep = 95,
        NumPad0 = 96, NumPad1, NumPad2, NumPad3, NumPad4, NumPad5, NumPad6, NumPad7, NumPad8, NumPad9, Multiply = 106, Add = 107, Separator = 108, Subtract = 109, Decimal = 110, Divide = 111,
        F1 = 112, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, NumLock = 144, Scroll = 145,
        LeftShift = 160, RightShift = 161, LeftControl = 162, RightControl = 163, LeftAlt = 164, RightAlt = 165, BrowserBack = 166, BrowserForward, BrowserRefresh, BrowserStop, BrowserSearch, BrowserFavorites, BrowserHome,
        VolumeMute = 173, VolumeDown, VolumeUp, MediaNextTrack, MediaPreviousTrack, MediaStop, MediaPlayPause, LaunchMail, SelectMedia, LaunchApplication1, LaunchApplication2,
        OemSemicolon = 186, OemPlus, OemComma, OemMinus, OemPeriod, OemQuestion, OemTilde, ChatPadGreen = 202, ChatPadOrange = 203, OemOpenBrackets = 219, OemPipe, OemCloseBrackets, OemQuotes, Oem8, OemBackslash = 226, ProcessKey = 229,
        OemCopy = 242, OemAuto = 243, OemEnlW = 244, Attn = 246, Crsel = 247, Exsel = 248, EraseEof = 249, Play = 250, Zoom = 251, Pa1 = 253, OemClear = 254
    }
    public struct KeyboardState
    {
        uint a, b, c, d, e, f, g, h;
        internal KeyboardState(bool lee) { a = Motor.Teclas(0); b = Motor.Teclas(1); c = Motor.Teclas(2); d = Motor.Teclas(3); e = Motor.Teclas(4); f = Motor.Teclas(5); g = Motor.Teclas(6); h = Motor.Teclas(7); }
        uint P(int i) { switch (i) { case 0: return a; case 1: return b; case 2: return c; case 3: return d; case 4: return e; case 5: return f; case 6: return g; default: return h; } }
        public bool IsKeyDown(Keys k) { return (P((int)k >> 5 & 7) >> ((int)k & 31) & 1) != 0; }
        public bool IsKeyUp(Keys k) { return !IsKeyDown(k); }
        public Keys[] GetPressedKeys()
        {
            int n = 0;
            for (int i = 0; i < 256; i++) if (IsKeyDown((Keys)i)) n++;
            Keys[] r = new Keys[n];
            n = 0;
            for (int i = 0; i < 256; i++) if (IsKeyDown((Keys)i)) r[n++] = (Keys)i;
            return r;
        }
        public override bool Equals(object o) { return o is KeyboardState && this == (KeyboardState)o; }
        public override int GetHashCode() { return (int)(a ^ b ^ c); }
        public static bool operator ==(KeyboardState x, KeyboardState y) { return x.a == y.a && x.b == y.b && x.c == y.c && x.d == y.d && x.e == y.e && x.f == y.f && x.g == y.g && x.h == y.h; }
        public static bool operator !=(KeyboardState x, KeyboardState y) { return !(x == y); }
    }
    public static class Keyboard
    {
        public static KeyboardState GetState() { return new KeyboardState(true); }
        public static KeyboardState GetState(PlayerIndex i) { return new KeyboardState(true); }
    }
    public struct MouseState
    {
        internal int x, y, b, r;
        ButtonState E(int m) { return (b & m) != 0 ? ButtonState.Pressed : ButtonState.Released; }
        public int X { get { return x; } }
        public int Y { get { return y; } }
        public int ScrollWheelValue { get { return r; } }
        public ButtonState LeftButton { get { return E(1); } }
        public ButtonState RightButton { get { return E(2); } }
        public ButtonState MiddleButton { get { return E(4); } }
    }
    public static class Mouse { public static MouseState GetState() { MouseState m = new MouseState(); m.x = Motor.Raton(0); m.y = Motor.Raton(1); m.b = Motor.Raton(2); m.r = Motor.Raton(3); return m; } }
}
namespace Microsoft.Xna.Framework.Audio
{
    public enum AudioStopOptions { AsAuthored, Immediate }
    public class AudioEmitter { internal Vector3 p; public Vector3 Position { get { return p; } set { p = value; } } }
    public class AudioListener { internal Vector3 p; public Vector3 Position { get { return p; } set { p = value; } } }
    public class AudioEngine
    {
        public AudioEngine(string r) { Motor.SonidoAbre(r); }
        public AudioCategory GetCategory(string n) { return new AudioCategory(Motor.CategoriaDe(n)); }
        public void SetGlobalVariable(string n, float v) { Motor.SonidoVariable(n, v); }
        public void Update() { Motor.SonidoCuadro(); }
    }
    public class WaveBank { internal string r; public WaveBank(AudioEngine e, string x) { Motor.SonidoBanco(null, x); } }
    public class SoundBank { public SoundBank(AudioEngine e, string x) { Motor.SonidoBanco(x, null); } public Cue GetCue(string n) { return new Cue(n); } }
    public struct AudioCategory
    {
        int c;
        internal AudioCategory(int i) { c = i; }
        public void Stop(AudioStopOptions o) { Motor.Categoria(c, o == AudioStopOptions.Immediate ? 4 : 0, 0f); }
        public void Pause() { Motor.Categoria(c, 1, 0f); }
        public void Resume() { Motor.Categoria(c, 2, 0f); }
        public void SetVolume(float v) { Motor.Categoria(c, 3, v); }
    }
    public sealed class Cue : IDisposable
    {
        internal int id;  // al desaparecer el objeto, lo que suene sigue hasta su final (nucleo.cpp)
        internal Cue(string n) { id = Motor.CueNuevo(n); if (id == 0) throw new IndexOutOfRangeException(n); }
        public bool IsStopped { get { return Motor.CueEstado(id) == 3; } }
        public bool IsStopping { get { return Motor.CueEstado(id) == 2; } }
        public bool IsPlaying { get { return Motor.CueEstado(id) == 1; } }
        public bool IsDisposed { get { return id == 0; } }
        public void Play() { Motor.CueToca(id); }
        public void Stop(AudioStopOptions o) { Motor.CuePara(id, o == AudioStopOptions.Immediate); }
        public void SetVariable(string n, float v) { Motor.CueVariable(id, n, v); }
        public void Apply3D(AudioListener l, AudioEmitter e) { Motor.Cue3D(id, e.p.X, e.p.Y, e.p.Z, l.p.X, l.p.Y, l.p.Z); }
        public void Dispose() { if (id != 0) { Motor.CuePara(id, true); Motor.CueSuelta(id); id = 0; } }
    }
}
namespace Microsoft.Xna.Framework.Media
{
    public sealed class Video { internal int id; internal Video(int i) { id = i; } }
    public sealed class VideoPlayer
    {
        Video v; Texture2D t; int ult;
        public void Play(Video x) { v = x; Motor.VideoToca(x.id); }
        public Texture2D GetTexture() { int i = Motor.VideoTextura(v.id); if (t == null || ult != i) { t = new Texture2D(i); ult = i; } return t; }
    }
}
namespace EasyStorage  // guardado: mismo orden de avisos que el original, con archivos normales
{
    public delegate void FileAction(Stream s);
    public enum SaveDeviceEventResponse { Nothing, Prompt, Force }
    public class SaveDeviceEventArgs : EventArgs { SaveDeviceEventResponse r; public SaveDeviceEventResponse Response { get { return r; } set { r = value; } } }
    public interface ISaveDevice { bool IsReady { get; } bool FileExists(string c, string f); void Load(string c, string f, FileAction a); void Save(string c, string f, FileAction a); }
    public interface IAsyncSaveDevice : ISaveDevice { void SaveAsync(string c, string f, FileAction a); }
    public abstract class SaveDevice : IGameComponent, IUpdateable, IAsyncSaveDevice
    {
        bool pedido, listo;
        public event EventHandler<EventArgs> DeviceSelected;
        public event EventHandler<SaveDeviceEventArgs> DeviceSelectorCanceled;
        public event EventHandler<SaveDeviceEventArgs> DeviceDisconnected;
        public bool Enabled { get { return true; } }
        public int UpdateOrder { get { return 0; } }
        public bool IsReady { get { return listo; } }
        public virtual void Initialize() { }
        public void PromptForDevice() { pedido = true; }
        public void Update(GameTime t) { if (pedido) { pedido = false; listo = true; if (DeviceSelected != null) DeviceSelected(this, EventArgs.Empty); } }
        static string R(string c, string f) { return "guardar:" + c + "/" + f; }
        public bool FileExists(string c, string f) { return Motor.Existe(R(c, f)); }
        public void Load(string c, string f, FileAction a) { using (Stream s = new FileStream(R(c, f), FileMode.Open)) a(s); }
        public void Save(string c, string f, FileAction a) { using (Stream s = new FileStream(R(c, f), FileMode.Create)) a(s); }
        public void SaveAsync(string c, string f, FileAction a) { Save(c, f, a); }
    }
    public sealed class SharedSaveDevice : SaveDevice { }
}
