/* 
    Copyright (C) 2002 Aleksey Kochetov

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA 
*/

#include "stdafx.h"
#include <string>
#include <vector>
#include "Substitutor.h"
#include "Containers/Fastmap.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif

namespace Common
{
    using namespace std;

    void Substitutor::ResetContent ()
    {
        m_result.erase();
        m_whatFind.clear(); 
        m_withReplace.clear();
    }

    void Substitutor::AddPair (const char* find, const char* replace)
    {
        m_whatFind.push_back(find); 
        m_withReplace.push_back(replace);
    }

    void Substitutor::AddPair (const string& find, const string& replace)
    {
        m_whatFind.push_back(find); 
        m_withReplace.push_back(replace);
    }

    Substitutor& Substitutor::operator << (const char* input)
    {
        Containers::Fastmap<bool> fast_map;

        vector<string>::const_iterator 
            it(m_whatFind.begin()), end(m_whatFind.end());

        if (m_casesensitive)
        {
            for (; it != end; ++it)
                fast_map[(*it)[0]] = true;
        }
        else
        {
            for (; it != end; ++it)
                fast_map[static_cast<unsigned char>(toupper((*it)[0]))] = true;
        }

        const char* chunk_begin = input;
        const char* chunk_end   = input;

        while (*chunk_end)
        {
            if (m_casesensitive && fast_map[*chunk_end]
            || (!m_casesensitive && fast_map[static_cast<unsigned char>(toupper(*chunk_end))])) 
            {
                bool hit = false;
                it = m_whatFind.begin();

                int i(0);
                for (; it != end; ++it, i++) 
                {
                    const string& str = (*it);

                    if ((m_casesensitive && !strncmp(chunk_end, str.c_str(), str.size()))
                    || (!m_casesensitive && !strnicmp(chunk_end, str.c_str(), str.size())))
                    {
                        hit = true;
                        break;
                    }
                }

                if (hit)
                {
                    m_result.append(chunk_begin, chunk_end - chunk_begin);
                    m_result.append(m_withReplace[i].c_str(), m_withReplace[i].size());
                    chunk_end  += m_whatFind[i].size();
                    chunk_begin = chunk_end;
                    continue;
                }
            }
            chunk_end++;
        }

        m_result.append(chunk_begin);

        return *this;
    }

}// END namespace Common
