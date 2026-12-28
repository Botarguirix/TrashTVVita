// Biblioteca basica propia: la parte de .NET que usa el juego, escrita desde cero para el port.
// Se compila como "mscorlib" y el traductor la convierte a C++ junto con el juego. Lo marcado extern vive en src/rt.
using System.Collections;
using System.Collections.Generic;
using System.Runtime.CompilerServices;

namespace System
{
    public class Object
    {
        public Object() { }
        public virtual bool Equals(object o) { return (object)this == o; }
        public virtual int GetHashCode() { return RuntimeHelpers.GetHashCode(this); }
        public virtual string ToString() { return GetType().ToString(); }
        public static bool Equals(object a, object b) { return a == b || (a != null && b != null && a.Equals(b)); }
        public static bool ReferenceEquals(object a, object b) { return a == b; }
        [MethodImpl(MethodImplOptions.InternalCall)] public extern Type GetType();
        [MethodImpl(MethodImplOptions.InternalCall)] protected extern object MemberwiseClone();
    }
    public abstract class ValueType
    {
        public override bool Equals(object o) { return o != null && IgualBits(this, o); }
        public override int GetHashCode() { return HashBits(this); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool IgualBits(object a, object b);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int HashBits(object a);
    }
    public abstract class Enum : ValueType
    {
        [MethodImpl(MethodImplOptions.InternalCall)] public override extern string ToString();
        public string ToString(IFormatProvider p) { return ToString(); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern object Busca(Type t, string s, bool sinCaja);
        public static object Parse(Type t, string s, bool ignoreCase)
        {
            if (s == null) throw new ArgumentNullException("value");
            object o = Busca(t, s, ignoreCase);
            if (o == null) throw new ArgumentException(s);
            return o;
        }
    }
    public struct Void { }
    public struct Boolean : IEquatable<bool>
    {
        bool m_value;
        public bool Equals(bool o) { return m_value == o; }
        public override bool Equals(object o) { return o is bool && (bool)o == m_value; }
        public override int GetHashCode() { return m_value ? 1 : 0; }
        public override string ToString() { return m_value ? "True" : "False"; }
        public static bool TryParse(string s, out bool r)
        {
            r = false;
            if (s == null) return false;
            s = s.Trim().ToUpperInvariant();
            if (s == "TRUE") { r = true; return true; }
            return s == "FALSE";
        }
        public static bool Parse(string s) { bool r; if (s == null) throw new ArgumentNullException("value"); if (!TryParse(s, out r)) throw new FormatException(s); return r; }
    }
    public struct Char : IEquatable<char>
    {
        char m_value;
        public bool Equals(char o) { return m_value == o; }
        public override bool Equals(object o) { return o is char && (char)o == m_value; }
        public override int GetHashCode() { return m_value; }
        public override string ToString() { return new string(m_value, 1); }
        public string ToString(IFormatProvider p) { return ToString(); }
        public static bool IsWhiteSpace(char c) { return c == ' ' || (c >= '\t' && c <= '\r') || c == '\x00a0' || c == '\x0085'; }
    }
    public struct SByte { sbyte m_value; public override string ToString() { return ((int)m_value).ToString(); } }
    public struct Byte { byte m_value; public override string ToString() { return ((int)m_value).ToString(); } }
    public struct Int16 { short m_value; public override string ToString() { return ((int)m_value).ToString(); } }
    public struct UInt16 { ushort m_value; public override string ToString() { return ((int)m_value).ToString(); } }
    public struct Int32 : IEquatable<int>, IComparable<int>
    {
        int m_value;
        public const int MaxValue = 0x7fffffff;
        public const int MinValue = -0x7fffffff - 1;
        public bool Equals(int o) { return m_value == o; }
        public int CompareTo(int o) { return m_value < o ? -1 : m_value > o ? 1 : 0; }
        public override bool Equals(object o) { return o is int && (int)o == m_value; }
        public override int GetHashCode() { return m_value; }
        public override string ToString() { return Texto(m_value); }
        public string ToString(IFormatProvider p) { return Texto(m_value); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Texto(int v);
        // 0 bien, 1 mal escrito, 2 no cabe
        static int Lee(string s, out int r)
        {
            r = 0;
            int i = 0, n = s.Length;
            while (i < n && Char.IsWhiteSpace(s[i])) i++;
            while (n > i && (Char.IsWhiteSpace(s[n - 1]) || s[n - 1] == '\0')) n--;
            bool neg = false;
            if (i < n && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
            if (i >= n) return 1;
            long v = 0;
            bool grande = false;
            for (; i < n; i++)
            {
                int d = s[i] - '0';
                if (d < 0 || d > 9) return 1;
                v = v * 10 + d;
                if (v > 0x80000000L) { grande = true; v = 0x80000001L; }
            }
            if (neg) v = -v;
            if (grande || v > 0x7fffffff || v < -0x80000000L) return 2;
            r = (int)v;
            return 0;
        }
        public static bool TryParse(string s, out int r) { r = 0; return s != null && Lee(s, out r) == 0; }
        public static int Parse(string s)
        {
            int r;
            if (s == null) throw new ArgumentNullException("s");
            int e = Lee(s, out r);
            if (e == 1) throw new FormatException(s);
            if (e == 2) throw new OverflowException(s);
            return r;
        }
        public static int Parse(string s, IFormatProvider p) { return Parse(s); }
    }
    public struct UInt32 { uint m_value; public override string ToString() { return ((long)m_value).ToString(); } }
    public struct Int64 { long m_value; public override string ToString() { return Texto(m_value); } [MethodImpl(MethodImplOptions.InternalCall)] static extern string Texto(long v); }
    public struct UInt64 { ulong m_value; public override string ToString() { return ((long)m_value).ToString(); } }
    public struct IntPtr { unsafe void* m_value; public static readonly IntPtr Zero; }
    public struct UIntPtr { unsafe void* m_value; }
    public struct Single : IEquatable<float>, IComparable<float>
    {
        float m_value;
        public static bool IsNaN(float f) { return f != f; }
        public bool Equals(float o) { return m_value == o || (IsNaN(m_value) && IsNaN(o)); }
        public int CompareTo(float o)
        {
            if (m_value < o) return -1;
            if (m_value > o) return 1;
            if (m_value == o) return 0;
            if (IsNaN(m_value)) return IsNaN(o) ? 0 : -1;
            return 1;
        }
        public override bool Equals(object o) { return o is float && Equals((float)o); }
        public override string ToString() { return Texto(m_value); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Texto(float v);
    }
    public struct Double
    {
        double m_value;
        public override string ToString() { return Texto(m_value); }
        public string ToString(IFormatProvider p) { return Texto(m_value); }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Texto(double v);
        [MethodImpl(MethodImplOptions.InternalCall)] internal static extern bool Lee(string s, out double v);
    }

    public sealed class String : IEquatable<string>, IEnumerable<char>
    {
        int _largo;
        char _firstChar;
        public static readonly string Empty = "";
        [MethodImpl(MethodImplOptions.InternalCall)] public extern String(char c, int n);
        [MethodImpl(MethodImplOptions.InternalCall)] extern string CreateString(char c, int n);
        public int Length { get { return _largo; } }
        [IndexerName("Chars")] public extern char this[int i] { [MethodImpl(MethodImplOptions.InternalCall)] get; }
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Une(string a, string b);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern bool Iguales(string a, string b);
        [MethodImpl(MethodImplOptions.InternalCall)] extern string Trozo(int i, int n);
        [MethodImpl(MethodImplOptions.InternalCall)] extern int Halla(string s, int desde);
        [MethodImpl(MethodImplOptions.InternalCall)] extern int HallaAtras(string s);
        [MethodImpl(MethodImplOptions.InternalCall)] public extern string ToUpperInvariant();
        [MethodImpl(MethodImplOptions.InternalCall)] public extern string ToLowerInvariant();
        [MethodImpl(MethodImplOptions.InternalCall)] public override extern int GetHashCode();
        public bool Equals(string o) { return Iguales(this, o); }
        public override bool Equals(object o) { return o is string && Iguales(this, (string)o); }
        public override string ToString() { return this; }
        public static bool operator ==(string a, string b) { return Iguales(a, b); }
        public static bool operator !=(string a, string b) { return !Iguales(a, b); }
        public static bool IsNullOrEmpty(string s) { return s == null || s._largo == 0; }
        static string T(object o) { return o == null ? "" : o.ToString(); }
        public static string Concat(string a, string b) { return Une(a, b); }
        public static string Concat(string a, string b, string c) { return Une(Une(a, b), c); }
        public static string Concat(string a, string b, string c, string d) { return Une(Une(a, b), Une(c, d)); }
        public static string Concat(object a) { return T(a); }
        public static string Concat(object a, object b) { return Une(T(a), T(b)); }
        public static string Concat(object a, object b, object c) { return Une(Une(T(a), T(b)), T(c)); }
        public static string Concat(params object[] v) { string r = ""; for (int i = 0; i < v.Length; i++) r = Une(r, T(v[i])); return r; }
        public static string Concat(params string[] v) { string r = ""; for (int i = 0; i < v.Length; i++) r = Une(r, v[i]); return r; }
        public static string Join(string s, params string[] v) { string r = ""; for (int i = 0; i < v.Length; i++) r = Une(i == 0 ? "" : Une(r, s), v[i]); return r; }
        public static string Format(string f, object a)
        {
            int i = f.IndexOf("{0}", 0);
            return i < 0 ? f : Une(Une(f.Substring(0, i), T(a)), f.Substring(i + 3));
        }
        public string Substring(int i) { return Substring(i, _largo - i); }
        public string Substring(int i, int n)
        {
            if (i < 0 || i > _largo) throw new ArgumentOutOfRangeException("startIndex");
            if (n < 0 || i > _largo - n) throw new ArgumentOutOfRangeException("length");
            return Trozo(i, n);
        }
        public string Remove(int i)
        {
            if (i < 0 || i >= _largo) throw new ArgumentOutOfRangeException("startIndex");
            return Trozo(0, i);
        }
        public string Remove(int i, int n)
        {
            if (i < 0) throw new ArgumentOutOfRangeException("startIndex");
            if (n < 0 || n > _largo - i) throw new ArgumentOutOfRangeException("count");
            return Une(Trozo(0, i), Trozo(i + n, _largo - i - n));
        }
        public string Trim()
        {
            int a = 0, b = _largo;
            while (a < b && Char.IsWhiteSpace(this[a])) a++;
            while (b > a && Char.IsWhiteSpace(this[b - 1])) b--;
            return Trozo(a, b - a);
        }
        public int IndexOf(string s) { return IndexOf(s, 0); }
        public int IndexOf(string s, int d)
        {
            if (s == null) throw new ArgumentNullException("value");
            if (d < 0 || d > _largo) throw new ArgumentOutOfRangeException("startIndex");
            return Halla(s, d);
        }
        public int LastIndexOf(string s) { if (s == null) throw new ArgumentNullException("value"); return HallaAtras(s); }
        public int LastIndexOf(char c) { for (int i = _largo - 1; i >= 0; i--) if (this[i] == c) return i; return -1; }
        public bool Contains(string s) { return IndexOf(s, 0) >= 0; }
        internal char[] ToCharArray() { char[] r = new char[_largo]; for (int i = 0; i < r.Length; i++) r[i] = this[i]; return r; }
        IEnumerator<char> IEnumerable<char>.GetEnumerator() { return ((IEnumerable<char>)ToCharArray()).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return ((IEnumerable<char>)ToCharArray()).GetEnumerator(); }
    }

    public abstract class Array : IEnumerable
    {
        [MethodImpl(MethodImplOptions.InternalCall)] public extern int GetLength(int d);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern int Total(Array a);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Mueve(Array a, int i, Array b, int j, int n);
        [MethodImpl(MethodImplOptions.InternalCall)] static extern void Borra(Array a, int i, int n);
        public int Length { get { return Total(this); } }
        public static void Copy(Array a, int i, Array b, int j, int n)
        {
            if (a == null || b == null) throw new ArgumentNullException("array");
            if (n < 0 || i < 0 || j < 0) throw new ArgumentOutOfRangeException("length");
            if (i > Total(a) - n || j > Total(b) - n) throw new ArgumentException("length");
            Mueve(a, i, b, j, n);
        }
        public static void Clear(Array a, int i, int n)
        {
            if (i < 0 || n < 0 || i > Total(a) - n) throw new IndexOutOfRangeException();
            Borra(a, i, n);
        }
        public void CopyTo(Array b, int i) { Copy(this, 0, b, i, Length); }
        public IEnumerator GetEnumerator() { throw new NotSupportedException(); }
        // Interfaces genericas de las listas fijas: el traductor las busca con estos nombres.
        internal IEnumerator<T> InternalArray__IEnumerable_GetEnumerator<T>() { return new RecorreLista<T>((T[])(object)this); }
        internal int InternalArray__ICollection_get_Count<T>() { return Length; }
        internal bool InternalArray__ICollection_get_IsReadOnly<T>() { return true; }
        internal void InternalArray__ICollection_Add<T>(T x) { throw new NotSupportedException(); }
        internal void InternalArray__ICollection_Clear<T>() { throw new NotSupportedException(); }
        internal bool InternalArray__ICollection_Remove<T>(T x) { throw new NotSupportedException(); }
        internal bool InternalArray__ICollection_Contains<T>(T x) { return InternalArray__IndexOf<T>(x) >= 0; }
        internal void InternalArray__ICollection_CopyTo<T>(T[] d, int i) { Copy(this, 0, d, i, Length); }
        internal T InternalArray__get_Item<T>(int i) { return ((T[])(object)this)[i]; }
        internal void InternalArray__set_Item<T>(int i, T v) { ((T[])(object)this)[i] = v; }
        internal void InternalArray__Insert<T>(int i, T v) { throw new NotSupportedException(); }
        internal void InternalArray__RemoveAt<T>(int i) { throw new NotSupportedException(); }
        internal int InternalArray__IndexOf<T>(T x)
        {
            T[] a = (T[])(object)this;
            EqualityComparer<T> c = EqualityComparer<T>.Default;
            for (int i = 0; i < a.Length; i++) if (c.Equals(a[i], x)) return i;
            return -1;
        }
    }
    sealed class RecorreLista<T> : IEnumerator<T>
    {
        T[] a; int i = -1;
        public RecorreLista(T[] x) { a = x; }
        public T Current { get { return a[i]; } }
        object IEnumerator.Current { get { return a[i]; } }
        public bool MoveNext() { return ++i < a.Length; }
        public void Dispose() { }
    }

    public abstract class Delegate
    {
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern Delegate Combine(Delegate a, Delegate b);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern Delegate Remove(Delegate a, Delegate b);
    }
    public abstract class MulticastDelegate : Delegate { }
    public delegate void EventHandler<T>(object sender, T e);
    public delegate int Comparison<T>(T a, T b);
    public class EventArgs { public static readonly EventArgs Empty = new EventArgs(); }

    public struct Nullable<T> where T : struct
    {
        bool hasValue; internal T value;
        public Nullable(T v) { value = v; hasValue = true; }
        public bool HasValue { get { return hasValue; } }
        public T Value { get { if (!hasValue) throw new InvalidOperationException("Nullable"); return value; } }
        public T GetValueOrDefault() { return value; }
        public static implicit operator Nullable<T>(T v) { return new Nullable<T>(v); }
    }

    public class Exception
    {
        string mensaje;
        public Exception() { }
        public Exception(string m) { mensaje = m; }
        public virtual string Message { get { return mensaje == null ? GetType().ToString() : mensaje; } }
        public virtual string StackTrace { get { return ""; } }
        public override string ToString() { return GetType().ToString() + ": " + Message; }
    }
    public class SystemException : Exception { public SystemException() { } public SystemException(string m) : base(m) { } }
    public class ArithmeticException : SystemException { public ArithmeticException() { } public ArithmeticException(string m) : base(m) { } }
    public class NullReferenceException : SystemException { public NullReferenceException(string m) : base(m) { } }
    public class IndexOutOfRangeException : SystemException { public IndexOutOfRangeException() { } public IndexOutOfRangeException(string m) : base(m) { } }
    public class InvalidCastException : SystemException { public InvalidCastException(string m) : base(m) { } }
    public class DivideByZeroException : ArithmeticException { public DivideByZeroException(string m) : base(m) { } }
    public class OverflowException : ArithmeticException { public OverflowException(string m) : base(m) { } }
    public class NotSupportedException : SystemException { public NotSupportedException() { } public NotSupportedException(string m) : base(m) { } }
    public class NotImplementedException : SystemException { public NotImplementedException() { } public NotImplementedException(string m) : base(m) { } }
    public class FormatException : SystemException { public FormatException(string m) : base(m) { } }
    public class ArgumentException : SystemException { public ArgumentException(string m) : base(m) { } }
    public class ArgumentOutOfRangeException : ArgumentException { public ArgumentOutOfRangeException(string m) : base(m) { } }
    public class ArgumentNullException : ArgumentException { public ArgumentNullException(string m) : base(m) { } }
    public class InvalidOperationException : SystemException { public InvalidOperationException(string m) : base(m) { } }

    public abstract class Type : Reflection.MemberInfo
    {
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern Type GetTypeFromHandle(RuntimeTypeHandle h);
        public static bool operator ==(Type a, Type b) { return (object)a == (object)b; }
        public static bool operator !=(Type a, Type b) { return (object)a != (object)b; }
        public Reflection.FieldInfo[] GetFields() { throw new NotSupportedException(); }  // solo lo usaba THData.DeepClone: lo resuelve el traductor
    }
    sealed class RuntimeType : Type
    {
        [MethodImpl(MethodImplOptions.InternalCall)] extern string Nom(bool entero);
        public override string Name { get { return Nom(false); } }
        public override string ToString() { return Nom(true); }
    }
    public struct RuntimeTypeHandle { IntPtr value; }
    public struct RuntimeFieldHandle { IntPtr value; }
    public class Attribute { }
    public enum AttributeTargets { All = 0x7fff }
    public sealed class AttributeUsageAttribute : Attribute { public AttributeUsageAttribute(AttributeTargets t) { } public bool AllowMultiple { get { return false; } set { } } public bool Inherited { get { return true; } set { } } }
    public sealed class ParamArrayAttribute : Attribute { }
    public sealed class FlagsAttribute : Attribute { }

    public interface IDisposable { void Dispose(); }
    public interface IEquatable<T> { bool Equals(T o); }
    public interface IComparable<T> { int CompareTo(T o); }
    public interface IFormatProvider { }
    public interface IServiceProvider { object GetService(Type t); }

    public static class Math
    {
        public const double PI = 3.1415926535897931;
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Pow(double a, double b);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Atan2(double a, double b);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Cos(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Sin(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Sqrt(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Exp(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Round(double a);  // al par mas cercano
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern double Abs(double a);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern float Abs(float a);
        public static int Abs(int a) { if (a == Int32.MinValue) throw new OverflowException("Abs"); return a < 0 ? -a : a; }
        public static float Max(float a, float b) { return a > b || Single.IsNaN(a) ? a : b; }
        public static float Min(float a, float b) { return a < b || Single.IsNaN(a) ? a : b; }
        public static int Max(int a, int b) { return a >= b ? a : b; }
        public static int Min(int a, int b) { return a <= b ? a : b; }
    }

    // El mismo generador que .NET (resta de Knuth): con igual semilla, igual serie.
    public class Random
    {
        const int Tope = 0x7fffffff, Semilla = 161803398;
        int inext, inextp;
        int[] t = new int[56];
        public Random() : this(Environment.TickCount) { }
        public Random(int s)
        {
            int m = s == Int32.MinValue ? Tope : Math.Abs(s);
            int mj = Semilla - m, mk = 1;
            t[55] = mj;
            for (int i = 1; i < 55; i++)
            {
                int ii = 21 * i % 55;
                t[ii] = mk;
                mk = mj - mk;
                if (mk < 0) mk += Tope;
                mj = t[ii];
            }
            for (int k = 1; k < 5; k++)
                for (int i = 1; i < 56; i++) { t[i] -= t[1 + (i + 30) % 55]; if (t[i] < 0) t[i] += Tope; }
            inext = 0; inextp = 21;
        }
        int Saca()
        {
            if (++inext >= 56) inext = 1;
            if (++inextp >= 56) inextp = 1;
            int r = t[inext] - t[inextp];
            if (r == Tope) r--;
            if (r < 0) r += Tope;
            t[inext] = r;
            return r;
        }
        public virtual double NextDouble() { return Saca() * (1.0 / Tope); }
        public virtual int Next(int max) { if (max < 0) throw new ArgumentOutOfRangeException("maxValue"); return (int)(NextDouble() * max); }
        public virtual int Next(int min, int max)
        {
            if (min > max) throw new ArgumentOutOfRangeException("minValue");
            long d = (long)max - min;
            if (d <= 0x7fffffff) return (int)(NextDouble() * d) + min;
            int r = Saca();
            if (Saca() % 2 == 0) r = -r;
            double x = r;
            x += Tope - 1; x /= 2 * (uint)Tope - 1;
            return (int)((long)(x * d) + min);
        }
    }
    public static class Environment { public static extern int TickCount { [MethodImpl(MethodImplOptions.InternalCall)] get; } }
    public static class Console { public static void WriteLine(string s) { Vita.Motor.Anota(s); } }
    public static class Convert
    {
        public static int ToInt32(string s, IFormatProvider p) { return s == null ? 0 : Int32.Parse(s); }
        public static int ToInt32(int v) { return v; }
        public static bool ToBoolean(string s, IFormatProvider p) { return s != null && Boolean.Parse(s); }
        public static float ToSingle(string s, IFormatProvider p)
        {
            if (s == null) return 0f;
            double d;
            if (!Double.Lee(s, out d)) throw new FormatException(s);
            return (float)d;
        }
    }
    public struct TimeSpan
    {
        long ticks;
        public static readonly TimeSpan Zero;
        public TimeSpan(long t) { ticks = t; }
        public long Ticks { get { return ticks; } }
        public double TotalSeconds { get { return ticks * 1E-07; } }
        public double TotalMilliseconds { get { return ticks * 0.0001; } }
        public int Seconds { get { return (int)(ticks / 10000000 % 60); } }
        public static TimeSpan FromSeconds(double s) { double m = s * 1000 + (s >= 0 ? 0.5 : -0.5); return new TimeSpan((long)m * 10000); }
        public static TimeSpan FromTicks(long t) { return new TimeSpan(t); }
        public static TimeSpan operator +(TimeSpan a, TimeSpan b) { return new TimeSpan(a.ticks + b.ticks); }
        public static bool operator ==(TimeSpan a, TimeSpan b) { return a.ticks == b.ticks; }
        public static bool operator !=(TimeSpan a, TimeSpan b) { return a.ticks != b.ticks; }
    }
    public struct DateTime
    {
        long t;
        [MethodImpl(MethodImplOptions.InternalCall)] static extern string Reloj(bool hora);
        public static DateTime Now { get { return new DateTime(); } }
        public string ToLongDateString() { return Reloj(false); }
        public string ToLongTimeString() { return Reloj(true); }
    }
}
namespace System.Collections
{
    public interface IEnumerator { bool MoveNext(); object Current { get; } }
    public interface IEnumerable { IEnumerator GetEnumerator(); }
}
namespace System.Collections.Generic
{
    public interface IEnumerator<T> : IEnumerator, IDisposable { new T Current { get; } }
    public interface IEnumerable<T> : IEnumerable { new IEnumerator<T> GetEnumerator(); }
    public interface ICollection<T> : IEnumerable<T>
    {
        int Count { get; } bool IsReadOnly { get; }
        void Add(T x); void Clear(); bool Contains(T x); void CopyTo(T[] a, int i); bool Remove(T x);
    }
    public interface IList<T> : ICollection<T> { T this[int i] { get; set; } int IndexOf(T x); void Insert(int i, T x); void RemoveAt(int i); }

    public abstract class EqualityComparer<T>
    {
        static EqualityComparer<T> def;
        public static EqualityComparer<T> Default { get { if (def == null) def = CreateComparer(); return def; } }
        static EqualityComparer<T> CreateComparer() { return new ObjectEqualityComparer<T>(); }  // el traductor elige segun T
        public abstract bool Equals(T a, T b);
        public abstract int GetHashCode(T a);
    }
    sealed class GenericEqualityComparer<T> : EqualityComparer<T> where T : IEquatable<T>
    {
        public override bool Equals(T a, T b) { return a == null ? b == null : b != null && a.Equals(b); }
        public override int GetHashCode(T a) { return a == null ? 0 : a.GetHashCode(); }
    }
    sealed class ObjectEqualityComparer<T> : EqualityComparer<T>
    {
        public override bool Equals(T a, T b) { return a == null ? b == null : b != null && a.Equals(b); }
        public override int GetHashCode(T a) { return a == null ? 0 : a.GetHashCode(); }
    }

    public class List<T> : IList<T>
    {
        T[] v; int n, version;
        static readonly T[] vacia = new T[0];
        public List() { v = vacia; }
        public List(int c) { v = new T[c]; }
        public List(IEnumerable<T> e) { if (e == null) throw new ArgumentNullException("collection"); v = vacia; InsertaTodo(0, e); }
        public int Count { get { return n; } }
        public bool IsReadOnly { get { return false; } }
        public T this[int i]
        {
            get { if ((uint)i >= (uint)n) throw new ArgumentOutOfRangeException("index"); return v[i]; }
            set { if ((uint)i >= (uint)n) throw new ArgumentOutOfRangeException("index"); v[i] = value; version++; }
        }
        void Cabe(int m)
        {
            if (v.Length >= m) return;
            int c = v.Length == 0 ? 4 : v.Length * 2;
            if (c < m) c = m;
            T[] w = new T[c];
            if (n > 0) Array.Copy(v, 0, w, 0, n);
            v = w;
        }
        public void Add(T x) { if (n == v.Length) Cabe(n + 1); v[n++] = x; version++; }
        public void AddRange(IEnumerable<T> e) { if (e == null) throw new ArgumentNullException("collection"); InsertaTodo(n, e); }
        void InsertaTodo(int i, IEnumerable<T> e)
        {
            ICollection<T> c = e as ICollection<T>;
            if (c == null) { using (IEnumerator<T> r = e.GetEnumerator()) while (r.MoveNext()) Insert(i++, r.Current); return; }
            int m = c.Count;
            if (m == 0) return;
            T[] w = new T[m];
            c.CopyTo(w, 0);
            Cabe(n + m);
            if (i < n) Array.Copy(v, i, v, i + m, n - i);
            Array.Copy(w, 0, v, i, m);
            n += m; version++;
        }
        public void Clear() { if (n > 0) { Array.Clear(v, 0, n); n = 0; } version++; }
        public int IndexOf(T x)
        {
            EqualityComparer<T> c = EqualityComparer<T>.Default;
            for (int i = 0; i < n; i++) if (c.Equals(v[i], x)) return i;
            return -1;
        }
        public bool Contains(T x) { return IndexOf(x) >= 0; }
        public void CopyTo(T[] a, int i) { Array.Copy(v, 0, a, i, n); }
        public void Insert(int i, T x)
        {
            if ((uint)i > (uint)n) throw new ArgumentOutOfRangeException("index");
            if (n == v.Length) Cabe(n + 1);
            if (i < n) Array.Copy(v, i, v, i + 1, n - i);
            v[i] = x; n++; version++;
        }
        public bool Remove(T x) { int i = IndexOf(x); if (i < 0) return false; RemoveAt(i); return true; }
        public void RemoveAt(int i)
        {
            if ((uint)i >= (uint)n) throw new ArgumentOutOfRangeException("index");
            n--;
            if (i < n) Array.Copy(v, i + 1, v, i, n - i);
            v[n] = default(T); version++;
        }
        public T[] ToArray() { T[] r = new T[n]; Array.Copy(v, 0, r, 0, n); return r; }
        public Enumerator GetEnumerator() { return new Enumerator(this); }
        IEnumerator<T> IEnumerable<T>.GetEnumerator() { return new Enumerator(this); }
        IEnumerator IEnumerable.GetEnumerator() { return new Enumerator(this); }

        // Orden rapido de .NET 4.0: no conserva el orden de los iguales, y tiene que repetir exactamente el mismo resultado.
        public void Sort(Comparison<T> c)
        {
            if (c == null) throw new ArgumentNullException("comparison");
            if (n > 1) Rapido(v, 0, n - 1, c, 32);
            version++;
        }
        static void Cruza(T[] k, Comparison<T> c, int a, int b) { if (a != b && c(k[a], k[b]) > 0) { T x = k[a]; k[a] = k[b]; k[b] = x; } }
        static void Rapido(T[] k, int iz, int de, Comparison<T> c, int prof)
        {
            do
            {
                if (prof == 0) { Monton(k, iz, de, c); return; }
                int i = iz, j = de, m = i + ((j - i) >> 1);
                Cruza(k, c, i, m); Cruza(k, c, i, j); Cruza(k, c, m, j);
                T x = k[m];
                do
                {
                    while (c(k[i], x) < 0) i++;
                    while (c(x, k[j]) < 0) j--;
                    if (i > j) break;
                    if (i < j) { T y = k[i]; k[i] = k[j]; k[j] = y; }
                    i++; j--;
                } while (i <= j);
                prof--;
                if (j - iz <= de - i) { if (iz < j) Rapido(k, iz, j, c, prof); iz = i; }
                else { if (i < de) Rapido(k, i, de, c, prof); de = j; }
            } while (iz < de);
        }
        static void Monton(T[] k, int lo, int hi, Comparison<T> c)
        {
            int m = hi - lo + 1;
            for (int i = m / 2; i >= 1; i--) Baja(k, i, m, lo, c);
            for (int i = m; i > 1; i--) { T x = k[lo]; k[lo] = k[lo + i - 1]; k[lo + i - 1] = x; Baja(k, 1, i - 1, lo, c); }
        }
        static void Baja(T[] k, int i, int m, int lo, Comparison<T> c)
        {
            T d = k[lo + i - 1];
            while (i <= m / 2)
            {
                int h = 2 * i;
                if (h < m && c(k[lo + h - 1], k[lo + h]) < 0) h++;
                if (!(c(d, k[lo + h - 1]) < 0)) break;
                k[lo + i - 1] = k[lo + h - 1];
                i = h;
            }
            k[lo + i - 1] = d;
        }

        public struct Enumerator : IEnumerator<T>
        {
            List<T> l; int i, version; T act;
            internal Enumerator(List<T> x) { l = x; i = 0; version = x.version; act = default(T); }
            public T Current { get { return act; } }
            object IEnumerator.Current { get { return act; } }
            public bool MoveNext()
            {
                if (version != l.version) throw new InvalidOperationException("Collection was modified");
                if (i < l.n) { act = l.v[i++]; return true; }
                act = default(T);
                return false;
            }
            public void Dispose() { }
        }
    }

    public class Dictionary<K, V>
    {
        int[] cubos = new int[17], sig = new int[8], hash = new int[8];
        K[] claves = new K[8]; V[] valores = new V[8]; int n;
        public Dictionary() { }
        public Dictionary(int c) { }
        int Halla(K k, int h)
        {
            EqualityComparer<K> c = EqualityComparer<K>.Default;
            for (int i = cubos[h % cubos.Length] - 1; i >= 0; i = sig[i] - 1) if (hash[i] == h && c.Equals(claves[i], k)) return i;
            return -1;
        }
        static int Resume(K k) { if (k == null) throw new ArgumentNullException("key"); return EqualityComparer<K>.Default.GetHashCode(k) & 0x7fffffff; }
        void Pon(K k, V v, bool nueva)
        {
            int h = Resume(k), i = Halla(k, h);
            if (i >= 0) { if (nueva) throw new ArgumentException("An item with the same key has already been added."); valores[i] = v; return; }
            if (n == claves.Length)
            {
                int m = n * 2;
                K[] a = new K[m]; V[] b = new V[m]; int[] c = new int[m];
                Array.Copy(claves, 0, a, 0, n); Array.Copy(valores, 0, b, 0, n); Array.Copy(hash, 0, c, 0, n);
                claves = a; valores = b; hash = c; sig = new int[m]; cubos = new int[m * 2 + 1];
                for (int j = 0; j < n; j++) { int q = hash[j] % cubos.Length; sig[j] = cubos[q]; cubos[q] = j + 1; }
            }
            int p = h % cubos.Length;
            claves[n] = k; valores[n] = v; hash[n] = h; sig[n] = cubos[p]; cubos[p] = ++n;
        }
        public int Count { get { return n; } }
        public void Add(K k, V v) { Pon(k, v, true); }
        public bool ContainsKey(K k) { return Halla(k, Resume(k)) >= 0; }
        public bool TryGetValue(K k, out V v) { int i = Halla(k, Resume(k)); v = i < 0 ? default(V) : valores[i]; return i >= 0; }
        public V this[K k]
        {
            get { V v; if (!TryGetValue(k, out v)) throw new KeyNotFoundException(); return v; }
            set { Pon(k, value, false); }
        }
        internal V Valor(int i) { return valores[i]; }
        public void Clear() { n = 0; cubos = new int[17]; sig = new int[8]; hash = new int[8]; claves = new K[8]; valores = new V[8]; }
    }
    public class KeyNotFoundException : SystemException { public KeyNotFoundException() : base("The given key was not present in the dictionary.") { } }
}
namespace System.Collections.ObjectModel
{
    public class Collection<T> : IList<T>
    {
        List<T> l = new List<T>();
        public int Count { get { return l.Count; } }
        public bool IsReadOnly { get { return false; } }
        public T this[int i] { get { return l[i]; } set { SetItem(i, value); } }
        public void Add(T x) { InsertItem(l.Count, x); }
        public void Insert(int i, T x) { InsertItem(i, x); }
        public void Clear() { ClearItems(); }
        public bool Contains(T x) { return l.Contains(x); }
        public int IndexOf(T x) { return l.IndexOf(x); }
        public void CopyTo(T[] a, int i) { l.CopyTo(a, i); }
        public bool Remove(T x) { int i = l.IndexOf(x); if (i < 0) return false; RemoveItem(i); return true; }
        public void RemoveAt(int i) { RemoveItem(i); }
        protected virtual void InsertItem(int i, T x) { l.Insert(i, x); }
        protected virtual void SetItem(int i, T x) { l[i] = x; }
        protected virtual void RemoveItem(int i) { l.RemoveAt(i); }
        protected virtual void ClearItems() { l.Clear(); }
        public IEnumerator<T> GetEnumerator() { return ((IEnumerable<T>)l).GetEnumerator(); }
        IEnumerator IEnumerable.GetEnumerator() { return GetEnumerator(); }
    }
}
namespace System.Linq
{
    public static class Enumerable
    {
        public static bool Contains<T>(this IEnumerable<T> e, T x)
        {
            ICollection<T> c = e as ICollection<T>;
            if (c != null) return c.Contains(x);
            EqualityComparer<T> q = EqualityComparer<T>.Default;
            using (IEnumerator<T> r = e.GetEnumerator()) while (r.MoveNext()) if (q.Equals(r.Current, x)) return true;
            return false;
        }
    }
}
namespace System.Threading
{
    public static class Interlocked  // la logica corre en un solo hilo
    {
        public static T CompareExchange<T>(ref T p, T v, T c) where T : class { T x = p; if ((object)x == (object)c) p = v; return x; }
    }
}
namespace System.Globalization
{
    public class CultureInfo : IFormatProvider { static CultureInfo inv; public static CultureInfo InvariantCulture { get { if (inv == null) inv = new CultureInfo(); return inv; } } }
}
namespace System.Diagnostics
{
    public static class Debug { public static void WriteLine(string s) { } }
    public sealed class DebuggableAttribute : Attribute { public enum DebuggingModes { None } public DebuggableAttribute(DebuggingModes m) { } }
}
namespace System.Reflection
{
    public abstract class MemberInfo { public virtual string Name { get { return ""; } } }
    public abstract class FieldInfo : MemberInfo { public object GetValue(object o) { throw new NotSupportedException(); } public void SetValue(object o, object v) { throw new NotSupportedException(); } }
    public sealed class DefaultMemberAttribute : Attribute { public DefaultMemberAttribute(string s) { } }
}
namespace System.Runtime.CompilerServices
{
    public enum MethodImplOptions { InternalCall = 0x1000 }
    public sealed class MethodImplAttribute : Attribute { public MethodImplAttribute(MethodImplOptions o) { } }
    public sealed class IndexerNameAttribute : Attribute { public IndexerNameAttribute(string s) { } }
    public sealed class ExtensionAttribute : Attribute { }
    public sealed class CompilerGeneratedAttribute : Attribute { }
    public sealed class CompilationRelaxationsAttribute : Attribute { public CompilationRelaxationsAttribute(int x) { } }
    public sealed class RuntimeCompatibilityAttribute : Attribute { public bool WrapNonExceptionThrows { get { return true; } set { } } }
    public static class RuntimeHelpers
    {
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern int GetHashCode(object o);
        [MethodImpl(MethodImplOptions.InternalCall)] public static extern void InitializeArray(Array a, RuntimeFieldHandle h);
        public static extern int OffsetToStringData { [MethodImpl(MethodImplOptions.InternalCall)] get; }
    }
}
namespace System.IO
{
    public class IOException : SystemException { public IOException(string m) : base(m) { } }
    public class DirectoryNotFoundException : IOException { public DirectoryNotFoundException() : base("directorio") { } }
    public class FileNotFoundException : IOException { public FileNotFoundException(string m) : base(m) { } }
    public enum FileMode { CreateNew = 1, Create, Open, OpenOrCreate, Truncate, Append }
    // Un archivo entero en memoria: se lee al abrir y se guarda de una vez al cerrar.
    public class Stream : IDisposable
    {
        internal byte[] datos; internal string ruta;
        public virtual void Dispose() { if (ruta != null && datos != null) { string r = ruta; ruta = null; Vita.Motor.Guarda(r, datos); } }
        public void Close() { Dispose(); }
    }
    public class FileStream : Stream
    {
        public FileStream(string r, FileMode m)
        {
            if (m == FileMode.Open) { datos = Vita.Motor.Lee(r); if (datos == null) throw new FileNotFoundException(r); }
            else if (m == FileMode.CreateNew && Vita.Motor.Existe(r)) throw new IOException(r);
            else { ruta = r; datos = new byte[0]; }
        }
    }
    public abstract class TextReader : IDisposable { public abstract string ReadLine(); public void Dispose() { } }
    public class StreamReader : TextReader
    {
        byte[] b; int p;
        public StreamReader(string r) { b = Vita.Motor.Lee(r); if (b == null) throw new FileNotFoundException(r); Marca(); }
        public StreamReader(Stream s) { b = s.datos; Marca(); }
        void Marca() { if (b.Length > 2 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf) p = 3; }
        public override string ReadLine()
        {
            if (p >= b.Length) return null;
            int i = p;
            while (i < b.Length && b[i] != 10 && b[i] != 13) i++;
            string s = Vita.Motor.Texto(b, p, i - p);
            if (i < b.Length) { if (b[i] == 13 && i + 1 < b.Length && b[i + 1] == 10) i++; i++; }
            p = i;
            return s;
        }
    }
    public abstract class TextWriter : IDisposable
    {
        public abstract void WriteLine(string s);
        public void WriteLine(int v) { WriteLine(v.ToString()); }
        public void WriteLine(float v) { WriteLine(v.ToString()); }
        public void WriteLine(bool v) { WriteLine(v.ToString()); }
        public virtual void Dispose() { }
    }
    public class StreamWriter : TextWriter
    {
        Stream s; string t = "";
        public StreamWriter(Stream x) { s = x; }
        public override void WriteLine(string l) { t = t + l + "\r\n"; }
        public override void Dispose() { if (s != null) { s.datos = Vita.Motor.Octetos(t); Stream x = s; s = null; x.Dispose(); } }
    }
    public abstract class FileSystemInfo { internal string ruta; public bool Exists { get { return Vita.Motor.Existe(ruta); } } public string Name { get { return Path.GetFileName(ruta); } } }
    public class FileInfo : FileSystemInfo { public FileInfo(string r) { ruta = r; } }
    public class DirectoryInfo : FileSystemInfo
    {
        public DirectoryInfo(string r) { ruta = r; }
        public FileInfo[] GetFiles(string patron)
        {
            string[] n = Vita.Motor.Lista(ruta);
            FileInfo[] r = new FileInfo[n.Length];
            for (int i = 0; i < r.Length; i++) r[i] = new FileInfo(ruta + "/" + n[i]);
            return r;
        }
    }
    public static class Path
    {
        internal static string GetFileName(string r) { for (int i = r.Length - 1; i >= 0; i--) if (r[i] == '/' || r[i] == '\\') return r.Substring(i + 1); return r; }
        public static string GetFileNameWithoutExtension(string r) { r = GetFileName(r); int i = r.LastIndexOf('.'); return i < 0 ? r : r.Substring(0, i); }
    }
}
namespace System.Windows.Forms  // solo la usaba la ventana sin borde de Windows
{
    public enum FormBorderStyle { None, FixedSingle, Fixed3D }
    public class Control { public static Control FromHandle(IntPtr h) { return new Form(); } public Form FindForm() { return (Form)this; } }
    public class Form : Control { public FormBorderStyle FormBorderStyle { set { } } }
}
