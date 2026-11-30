//------------------------------------------------------------------------------------------------
// GPS_Geo.c
// Conversão entre coordenadas de mundo (metros, plano X/Z) e coordenadas
// geodésicas (latitude/longitude em graus decimais).
//
// O mapeamento é afim (equivalente à interpolação de 3 cantos): suficiente
// para terrenos retangulares alinhados aos eixos. Se o seu terreno tiver
// rotação, troque WorldToLatLon por uma interpolação bilinear de 4 cantos.
//------------------------------------------------------------------------------------------------

class GPS_Georeference
{
    protected float m_fLatSouth;
    protected float m_fLatNorth;
    protected float m_fLonWest;
    protected float m_fLonEast;
    protected float m_fSizeX;
    protected float m_fSizeZ;
    protected bool  m_bZGrowsNorth;

    //------------------------------------------------------------------------------------------------
    void GPS_Georeference(float latSouth, float latNorth, float lonWest, float lonEast, float sizeX, float sizeZ, bool zGrowsNorth)
    {
        m_fLatSouth = latSouth;
        m_fLatNorth = latNorth;
        m_fLonWest = lonWest;
        m_fLonEast = lonEast;
        m_fSizeX = sizeX;
        m_fSizeZ = sizeZ;
        m_bZGrowsNorth = zGrowsNorth;
    }

    //------------------------------------------------------------------------------------------------
    // Cria a referência padrão. O tamanho do terreno é lido em runtime da
    // API do mapa (GetMapSizeX/GetMapSizeY) para não depender de constante.
    static GPS_Georeference CreateDefault()
    {
        float sx = GPS_Config.FALLBACK_SIZE_X;
        float sz = GPS_Config.FALLBACK_SIZE_Z;

        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        if (mapEntity)
        {
            int mx = mapEntity.GetMapSizeX();
            int mz = mapEntity.GetMapSizeY();
            if (mx > 0)
                sx = mx;
            if (mz > 0)
                sz = mz;
        }

        return new GPS_Georeference(GPS_Config.LAT_SOUTH, GPS_Config.LAT_NORTH, GPS_Config.LON_WEST, GPS_Config.LON_EAST, sx, sz, GPS_Config.Z_GROWS_NORTH);
    }

    //------------------------------------------------------------------------------------------------
    // Mundo (x, y, z) -> latitude/longitude em graus decimais.
    void WorldToLatLon(vector worldPos, out float lat, out float lon)
    {
        float fx = 0;
        float fz = 0;

        if (m_fSizeX > 0)
            fx = worldPos[0] / m_fSizeX;
        if (m_fSizeZ > 0)
            fz = worldPos[2] / m_fSizeZ;

        fx = Math.Clamp(fx, 0, 1);
        fz = Math.Clamp(fz, 0, 1);

        // Normaliza Z para que 0 = canto sul e 1 = canto norte.
        if (!m_bZGrowsNorth)
            fz = 1.0 - fz;

        lat = m_fLatSouth + fz * (m_fLatNorth - m_fLatSouth);
        lon = m_fLonWest + fx * (m_fLonEast - m_fLonWest);
    }

    //------------------------------------------------------------------------------------------------
    // Latitude/longitude -> mundo (x, y = 0, z). Útil para waypoints.
    vector LatLonToWorld(float lat, float lon)
    {
        float fx = 0;
        float fz = 0;

        float dLat = m_fLatNorth - m_fLatSouth;
        float dLon = m_fLonEast - m_fLonWest;

        if (Math.AbsFloat(dLat) > 0.000001)
            fz = (lat - m_fLatSouth) / dLat;
        if (Math.AbsFloat(dLon) > 0.000001)
            fx = (lon - m_fLonWest) / dLon;

        fx = Math.Clamp(fx, 0, 1);
        fz = Math.Clamp(fz, 0, 1);

        if (!m_bZGrowsNorth)
            fz = 1.0 - fz;

        return Vector(fx * m_fSizeX, 0, fz * m_fSizeZ);
    }

    //------------------------------------------------------------------------------------------------
    float GetSizeX()
    {
        return m_fSizeX;
    }

    //------------------------------------------------------------------------------------------------
    float GetSizeZ()
    {
        return m_fSizeZ;
    }
}

//------------------------------------------------------------------------------------------------
// Formatação de texto no estilo GPS.
//------------------------------------------------------------------------------------------------
class GPS_Format
{
    //------------------------------------------------------------------------------------------------
    // Formata um float com N casas decimais usando apenas aritmética inteira.
    // Evita depender de float.ToString(decimals, width), cuja assinatura muda
    // entre versões do engine.
    static string Fixed(float value, int decimals)
    {
        int scale = 1;
        int i = 0;
        while (i < decimals)
        {
            scale = scale * 10;
            i = i + 1;
        }

        float absValue = Math.AbsFloat(value);
        int scaled = (int)Math.Floor(absValue * scale + 0.5);
        int whole = scaled / scale;
        int frac = scaled - whole * scale;

        string sign = "";
        if (value < 0)
            sign = "-";

        if (decimals <= 0)
            return sign + string.Format("%1", whole);

        string fracText = string.Format("%1", frac);

        int digits = 1;
        int rest = frac;
        while (rest >= 10)
        {
            digits = digits + 1;
            rest = rest / 10;
        }

        while (digits < decimals)
        {
            fracText = "0" + fracText;
            digits = digits + 1;
        }

        return sign + string.Format("%1.%2", whole, fracText);
    }

    //------------------------------------------------------------------------------------------------
    static string Hemisphere(float value, bool isLat)
    {
        string hemi = "E";
        if (isLat)
            hemi = "N";

        if (value < 0)
        {
            if (isLat)
                hemi = "S";
            else
                hemi = "W";
        }

        return hemi;
    }

    //------------------------------------------------------------------------------------------------
    // Formato compacto: "49.71234 N   6.12345 W"
    static string DecimalDegrees(float lat, float lon)
    {
        float a = Math.AbsFloat(lat);
        float o = Math.AbsFloat(lon);
        return string.Format("%1 %2   %3 %4", Fixed(a, 5), Hemisphere(lat, true), Fixed(o, 5), Hemisphere(lon, false));
    }

    //------------------------------------------------------------------------------------------------
    // Formato graus/minutos/segundos: "49°42'44.4\"N"
    static string DMS(float value, bool isLat)
    {
        // Trabalha em decimos de segundo de arco (36000 por grau).
        // Assim o arredondamento faz o carry sozinho e nunca gera 60.0".
        int tenths = (int)Math.Floor(Math.AbsFloat(value) * 36000.0 + 0.5);

        int degrees = tenths / 36000;
        int rem = tenths - degrees * 36000;
        int minutes = rem / 600;
        int secTenths = rem - minutes * 600;
        int seconds = secTenths / 10;
        int fraction = secTenths - seconds * 10;

        string d = string.Format("%1", degrees);
        if (degrees < 10)
            d = "00" + d;
        else if (degrees < 100)
            d = "0" + d;

        string m = string.Format("%1", minutes);
        if (minutes < 10)
            m = "0" + m;

        string f = string.Format("%1", fraction);
        string s = string.Format("%1.%2", seconds, f);
        if (seconds < 10)
            s = "0" + s;

        return string.Format("%1°%2'%3\"%4", d, m, s, Hemisphere(value, isLat));
    }

    //------------------------------------------------------------------------------------------------
    static string LatLonDMS(float lat, float lon)
    {
        return DMS(lat, true) + "  " + DMS(lon, false);
    }

    //------------------------------------------------------------------------------------------------
    // Grid simples de 100 m (equivalente ao "easting/northing" do mapa).
    // Alternativa vanilla: SCR_MapEntity.GetGridLabel(pos, 2, 4, " ").
    static string Grid(vector pos)
    {
        int east = (int)Math.Floor(pos[0] / 100.0);
        int north = (int)Math.Floor(pos[2] / 100.0);
        return string.Format("%1 %2", east, north);
    }

    //------------------------------------------------------------------------------------------------
    // Normaliza um ângulo para o intervalo [0, 360).
    static float NormalizeHeading(float yaw)
    {
        float y = yaw;
        while (y < 0)
            y += 360.0;
        while (y >= 360.0)
            y -= 360.0;
        return y;
    }

    //------------------------------------------------------------------------------------------------
    // Rumo ("HDG") com cardeal: "127° SE"
    static string Heading(float yaw)
    {
        float y = NormalizeHeading(yaw);

        string cardinal = "N";
        if (y >= 22.5 && y < 67.5)
            cardinal = "NE";
        else if (y >= 67.5 && y < 112.5)
            cardinal = "E";
        else if (y >= 112.5 && y < 157.5)
            cardinal = "SE";
        else if (y >= 157.5 && y < 202.5)
            cardinal = "S";
        else if (y >= 202.5 && y < 247.5)
            cardinal = "SW";
        else if (y >= 247.5 && y < 292.5)
            cardinal = "W";
        else if (y >= 292.5 && y < 337.5)
            cardinal = "NW";

        return string.Format("%1° %2", (int)Math.Floor(y), cardinal);
    }
}
