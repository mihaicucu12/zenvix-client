// valori Lua <-> octeti, ca sa treaca evenimentele intre server si joc. Elementele trec ca numar (tabelul __ID / __BYID).
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}
struct LuaSer
{
	static void put(std::string& o, const void* p, size_t n) { o.append((const char*)p, n); }
	static bool wr(lua_State* L, int i, std::string& o, int depth = 0)
	{
		if (i < 0)
			i = lua_gettop(L) + i + 1;
		if (depth > 24 || !lua_checkstack(L, 8))
			return false;
		switch (lua_type(L, i))
		{
		case LUA_TBOOLEAN: o += lua_toboolean(L, i) ? 't' : 'f'; break;
		case LUA_TNUMBER:
		{
			double d = lua_tonumber(L, i);
			int32_t k = (d >= -2147483647.0 && d <= 2147483647.0) ? (int32_t)d : 0;
			if ((double)k == d)
			{
				o += 'i';
				put(o, &k, 4);
			}
			else
			{
				o += 'd';
				put(o, &d, 8);
			}
			break;
		}
		case LUA_TSTRING:
		{
			size_t n;
			const char* s = lua_tolstring(L, i, &n);
			uint32_t k = (uint32_t)n;
			o += 's';
			put(o, &k, 4);
			put(o, s, n);
			break;
		}
		case LUA_TTABLE:
		{
			o += '{';
			lua_pushnil(L);
			while (lua_next(L, i))
			{
				const int kt = lua_type(L, -2), vt = lua_type(L, -1);
				if (kt != LUA_TFUNCTION && vt != LUA_TFUNCTION && vt != LUA_TTHREAD)
				{
					wr(L, -2, o, depth + 1);
					wr(L, -1, o, depth + 1);
				}
				lua_pop(L, 1);
			}
			o += '}';
			break;
		}
		case LUA_TUSERDATA:
		{
			lua_getfield(L, LUA_REGISTRYINDEX, "zxID");
			lua_pushvalue(L, i);
			lua_rawget(L, -2);
			if (lua_isnumber(L, -1))
			{
				int32_t k = (int32_t)lua_tonumber(L, -1);
				o += 'e';
				put(o, &k, 4);
			}
			else
				o += 'n';
			lua_pop(L, 2);
			break;
		}
		default: o += 'n';
		}
		return true;
	}
	static bool rd(lua_State* L, const char*& p, const char* e, int depth = 0)
	{
		if (p >= e || depth > 24 || !lua_checkstack(L, 8))
			return false;
		auto need = [&](size_t n)
		{ return (size_t)(e - p) >= n; };
		switch (*p++)
		{
		case 't': lua_pushboolean(L, 1); return true;
		case 'f': lua_pushboolean(L, 0); return true;
		case 'n': lua_pushnil(L); return true;
		case 'i':
		{
			int32_t k;
			if (!need(4))
				return false;
			memcpy(&k, p, 4);
			p += 4;
			lua_pushnumber(L, k);
			return true;
		}
		case 'd':
		{
			double d;
			if (!need(8))
				return false;
			memcpy(&d, p, 8);
			p += 8;
			lua_pushnumber(L, d);
			return true;
		}
		case 's':
		{
			uint32_t k;
			if (!need(4))
				return false;
			memcpy(&k, p, 4);
			p += 4;
			if (!need(k))
				return false;
			lua_pushlstring(L, p, k);
			p += k;
			return true;
		}
		case 'e':
		{
			int32_t k;
			if (!need(4))
				return false;
			memcpy(&k, p, 4);
			p += 4;
			lua_getfield(L, LUA_REGISTRYINDEX, "zxBYID");
			lua_rawgeti(L, -1, k);
			lua_remove(L, -2);
			return true;
		}
		case '{':
			lua_newtable(L);
			while (p < e && *p != '}')
			{
				if (!rd(L, p, e, depth + 1))
					return false;
				if (!rd(L, p, e, depth + 1))
					return false;
				if (lua_isnil(L, -2) || (lua_type(L, -2) == LUA_TNUMBER && lua_tonumber(L, -2) != lua_tonumber(L, -2)))
					lua_pop(L, 2);
				else
					lua_rawset(L, -3);
			}
			if (p >= e)
				return false;
			++p;
			return true;
		}
		return false;
	}
	// linia nu are voie sa contina \n
	static std::string esc(const std::string& s)
	{
		std::string o;
		o.reserve(s.size() + 8);
		for (char c : s)
			if (c == '\n')
				o += "\\n";
			else if (c == '\\')
				o += "\\\\";
			else
				o += c;
		return o;
	}
	static std::string unesc(const char* s, size_t n)
	{
		std::string o;
		o.reserve(n);
		for (size_t i = 0; i < n; ++i)
			if (s[i] == '\\' && i + 1 < n)
				o += s[++i] == 'n' ? '\n' : '\\';
			else
				o += s[i];
		return o;
	}
	// ser(a, b, ...) -> sir ; unser(sir) -> a, b, ...
	static int lser(lua_State* L)
	{
		std::string o;
		const int n = lua_gettop(L);
		for (int i = 1; i <= n; ++i)
			wr(L, i, o);
		o = esc(o);
		lua_pushlstring(L, o.data(), o.size());
		return 1;
	}
	static int lunser(lua_State* L)
	{
		size_t n;
		const char* s = luaL_checklstring(L, 1, &n);
		const std::string b = unesc(s, n);
		lua_settop(L, 0);
		const char *p = b.data(), *e = p + b.size();
		while (p < e)
		{
			const int top = lua_gettop(L);
			if (!rd(L, p, e))
			{
				lua_settop(L, top);
				break;
			}
		}
		return lua_gettop(L);
	}
	// __ID si __BYID sunt tabele facute din prelude
	static int ltables(lua_State* L)
	{
		lua_pushvalue(L, 1);
		lua_setfield(L, LUA_REGISTRYINDEX, "zxID");
		lua_pushvalue(L, 2);
		lua_setfield(L, LUA_REGISTRYINDEX, "zxBYID");
		return 0;
	}
};
