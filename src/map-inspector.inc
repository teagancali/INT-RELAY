// Windows-only presentation inside Plot. Deliberately independent of
// the decorative HUD skins and of the automatic camera and queue.
    // A black box in the corner of the map, as tall as what it has to say.
    void inspector(Tick now,uint32_t* pixels){
        // Match the 14 logical pixels used in the category rail, regardless
        // of the zoom or the independent scale of the map symbols.
        const float pixel=view.manual.dpi;
        const int across=std::min(int(view.manual.infoWidth*pixel),view.mapWidth*3/5),edge=view.mapWidth-across;
        const float w=across/pixel,most=(view.mapHeight-std::ceil(26*u))/pixel;
        float h=view.manual.infoHeight?std::clamp(float(view.manual.infoHeight),std::min(130.f,most),most):most;
        // The title is drawn once the height is known.
        vector<std::function<void()>> opening;
        const Color ink(238,238,240),body(210,209,212),muted(167,166,170),divider(54,54,56);
        const auto* active=view.current();
        const bool catalogOnly=!active && !view.manual.catalogShip.empty();
        Metric id=active?active->type:catalogOnly?Marine:view.manual.layer;
        const bool air=id==PollutionMap && view.pollution;
        auto note=active && id==Aprs?active->item.aprs.get():nullptr;
        auto face=c.language==Language::English?L"Segoe UI Variable Text":c.locale().font;
        // Windows 10 doesn't have that one, and GDI+ draws nothing without it.
        if(savedFont(face,14.f)->GetLastStatus()!=Ok)face=L"Segoe UI";
        const SavedFont held[]{savedFont(face,14.f),savedFont(face,12.6f),savedFont(face,14.f,FontStyleBold),savedFont(face,18.f,FontStyleBold)};
        const Font &normal=*held[0],&small=*held[1],&heading=*held[2],&nameFont=*held[3];
        auto text=[&](const wstring& value,const Font& font,Color color,float x,float y,float width,
                      bool right=false,float height=21.f){
            if(value.empty() || width<=0)return;
            StringFormat fmt;
            fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            fmt.SetLineAlignment(StringAlignmentCenter);
            fmt.SetAlignment(right?StringAlignmentFar:StringAlignmentNear);
            fmt.SetTrimming(StringTrimmingEllipsisCharacter);
            SolidBrush b(color);
            g.DrawString(value.c_str(),-1,&font,RectF(x,y-height/2,width,height),&fmt,&b);
        };
        auto title=[&](const wstring& key){
            wstring label=c.tr(key);
            if(c.language!=Language::English || key==L"ICAO" || key==L"IATA" || key==L"Reported ETA" ||
               key==L"Station ID" || key==L"Volcano ID" || key==L"Cable ID" || key==L"Service ID" || key==L"Brightness I4" || key==L"Brightness I5")return label;
            if(key==L"GRND SPEED")return wstring(L"Ground speed");
            if(key==L"VERT SPEED")return wstring(L"Vertical speed");
            if(key==L"PEAK AQI")return wstring(L"Peak AQI");
            if(key==L"US AQI" || key==L"MMSI" || key==L"NORAD" || key.size()<4)return label;
            if(id>=RoadCameras && key.find_first_of(L"abcdefghijklmnopqrstuvwxyz")!=wstring::npos)return label;
            if(!label.empty())CharLowerBuffW(label.data()+1,DWORD(label.size()-1));
            return label;
        };
        const float pad=12,span=w-2*pad;
        opening.push_back([&,x=active?pad+23:pad]{
            if(active)symbol(id,pad+8,17,-1,body,.95f,active->item.glyph);
            text(c.tr(id==Count?(c.alertsOnly?L"Alerts only":L"Regional map"):readingName(id)),heading,body,x,17,w-x-pad);
        });
        auto name=active?active->item.name:view.manual.namedPin.valid()?view.manual.namedPin.name:c.place.name;
        auto description=active?active->item.description(c):wstring{};
        if(active && newsReading(id))description=(active->item.utc+c.reportAge()<view.utc?
            L"Earlier · ≈ ":L"≈ ")+description;
        if(!active){
            description=view.visible?std::to_wstring(view.visible)+L"  "+c.tr(L"In view"):wstring(c.tr(c.alertsOnly?L"No matching alerts":L"No reports"));
            if((id==Cables && !view.cables.empty()) || (id==Radar && (!view.radar.empty() || view.clouds)))
                description=channel(id).source;
        }
        if(catalogOnly){
            name=view.manual.catalogShip;
            description=c.tr(L"No position");
        }
        if(air){
            Instrument local;local.aqi=view.pollution->values[AirField::count/2];
            description=c.tr(local.airCategory());
        }
        float y=36;
        auto paragraph=[&](const wstring& value,const Font& font,Color color,float maxHeight){
            StringFormat fmt;
            fmt.SetTrimming(StringTrimmingEllipsisCharacter);
            fmt.SetFormatFlags(StringFormatFlagsLineLimit);
            RectF bounds,area(pad,y,span,maxHeight);
            g.MeasureString(value.c_str(),-1,&font,area,&fmt,&bounds);
            opening.push_back([&g=g,value,&font,color,area]{
                StringFormat fmt;
                fmt.SetTrimming(StringTrimmingEllipsisCharacter);
                fmt.SetFormatFlags(StringFormatFlagsLineLimit);
                SolidBrush brush(color);
                g.DrawString(value.c_str(),-1,&font,area,&fmt,&brush);
            });
            y+=std::min(maxHeight,bounds.Height)+5;
        };
        paragraph(name,nameFont,ink,newsReading(id)?std::clamp(h*.21f,52.f,120.f):52.f);
        if(!description.empty() && description!=name && description.size()<=44)
            paragraph(description,normal,muted,42);
        y+=4;
        opening.push_back([&,y]{line(pad,y,w-pad,y,divider);});
        const float begin=y+7,foot=active?37.f:7.f,usable=span;
        float bottom=h-foot,page=std::max(1.f,bottom-begin);
        const auto& manual=view.manual;
        auto fields=details(active,id,air);
        if(catalogOnly){
            fields.push_back({L"MMSI",std::to_wstring(manual.selected.track),L""});
            fields.insert(fields.end(),manual.registry.begin(),manual.registry.end());
        }
        if(active){
            // Keep the live telemetry first. Details from a later lookup
            // append at the bottom without moving already visible rows.
            auto append=[&](const FieldValue& field){
                for(const auto& row:fields)if(row.title==field.title)return;
                fields.push_back(field);
            };
            if(note && !note->text.empty())
                fields.insert(fields.begin(),{note->title,note->text,L""});
            const auto& item=active->item;
            if((datedReport(id) || active->projecting()) && item.utc)
                fields.insert(fields.begin(),{L"Last reported",L"",L"",item.utc,true});
            if(active->projecting()){
                const auto limit=Tick(FullMapView::Target::AirMotion::horizon);
                fields.insert(fields.begin(),{L"Position",view.utc>=item.utc+limit?
                    L"Estimate paused":L"Estimated",L""});
            }
            if(id==Marine && item.shipSource!=ShipSource::Aishub)
                append({L"Source",shipCredit(item.shipSource),L""});
            for(const auto& field:item.fields)append(field);
            for(const auto& field:item.extraFields)append(field);
            if(newsReading(id)){
                auto priority=[](const FieldValue& f){
                    if(f.title==L"Alert reason")return 0;
                    if(f.title==L"FairGazette · automated summary" || f.title==L"Feed excerpt")return 1;
                    if(f.title==L"UPDATED" || f.title==L"OUTLETS")return 2;
                    return 3;
                };
                std::stable_sort(fields.begin(),fields.end(),[&](auto& a,auto& b){return priority(a)<priority(b);});
            }
            if(description.size()>44 && description!=name)
                append({L"Description",description,L""});
            for(const auto& field:manual.registry)append(field);
        }
        // Measure in the current language and font. Short pairs share a
        // line, while longer values get the full width and wrap naturally.
        struct Row {
            wstring key,value;
            float top,height,keyHeight;
            Metric icon=Count;
            wstring url{};
        };
        vector<Row> rows;
        float total=0;
        // Keep the primary action close to the title. Long source lists
        // go after the actual report, inside the same scrollable area.
        auto action=[&](const ReportLink& link){
            rows.push_back({{},L"↗  "+link.title,total,28,0,Count,link.url});total+=28;
        };
        size_t actions=active?std::min<size_t>(newsReading(id)?2:1,active->item.sources.size()):0;
        for(size_t i=0;i<actions;++i)action(active->item.sources[i]);
        // Custom build: a plain sentence on what a craft is, asked for.
        const bool space=id==Satellites || id==CrewStations || id==Iss;
        if((active && (id==Aircraft || id==AirEmergency || id==Marine || space)) || catalogOnly){
            if(view.manual.about.empty()){
                wstring kind;
                if(active){
                    for(const auto& f:active->item.extraFields)if(f.title==L"Type code")kind=f.value;
                    if(id==Marine){
                        kind=active->item.subtitle;
                        for(const auto& f:active->item.fields)if(f.title==L"Ship type")kind=f.value;
                    }
                }
                const auto craft=id==AirEmergency?Aircraft:space?Satellites:catalogOnly?Marine:id;
                action({L"What is this?",L"explain:"+std::to_wstring(int(craft))+L"|"+name+L"|"+kind});
            }else fields.insert(fields.begin(),{view.manual.aboutByAi?L"What it is (AI, can be wrong)":
                                                view.manual.aboutPending?L"What it is (asking…)":L"What it is",view.manual.about,L""});
        }
        if(!active && manual.namedPin.valid())fields=manual.registry;
        if(!active && !air && fields.empty()){
            std::array<unsigned,ReadingEnd> counts{};
            for(auto& t:view.targets)if(view.inFrame(t))++counts[t.type];
            vector<Metric> layers;
            for(int i=0;i<ReadingEnd;++i)if(counts[i])layers.push_back(Metric(i));
            std::stable_sort(layers.begin(),layers.end(),[&](auto a,auto b){return counts[a]>counts[b];});
            float pitch=std::clamp(page/std::max<size_t>(1,layers.size()),24.f,28.f);
            for(auto type:layers){
                rows.push_back({c.tr(readingName(type)),std::to_wstring(counts[type]),total,pitch,0,type});
                total+=pitch;
            }
        }
        auto measure=[&](const wstring& value,const Font& font,float width){
            RectF bounds;
            g.MeasureString(value.c_str(),-1,&font,RectF(0,0,width,32000),nullptr,&bounds);
            return bounds;
        };
        for(const auto& field:fields){
            auto value=field.text(c),unit=c.tr(field.unit);
            if(value.empty())continue;
            if(!unit.empty())value+=(unit==L"°"?L"":L" ")+unit;
            auto key=field.title.empty()?wstring(c.tr(L"Updated")):title(field.title);
            float keyHeight=0,height=26;
            if(measure(key,normal,32000).Width+measure(value,normal,32000).Width+12>usable ||
               value.find_first_of(L"\r\n")!=wstring::npos){
                keyHeight=std::ceil(measure(key,small,usable).Height)+1;
                height=keyHeight+std::ceil(measure(value,normal,usable).Height)+9;
            }
            rows.push_back({std::move(key),std::move(value),total,height,keyHeight});
            total+=height;
        }
        if(active)for(size_t i=actions;i<active->item.sources.size();++i)action(active->item.sources[i]);
        if((active || catalogOnly || manual.namedPin.valid()) && !manual.attribution.empty()){
            rows.push_back({{},manual.attribution,total,27,0});total+=27;
        }
        const float need=begin+total+foot;
        if(picks)picks->infoNeed=int(std::ceil(need));
        if(need<h){h=need;bottom=h-foot;page=std::max(1.f,bottom-begin);}
        view.infoRect={edge,0,view.mapWidth,std::min(view.mapHeight,int(std::ceil(h*pixel))+1)};
        g.Flush(FlushIntentionSync);
        if(picks)keepUnder(picks->infoBox,view.infoRect,pixels);
        auto placed=g.Save();
        g.TranslateTransform(float(edge),0);
        g.ScaleTransform(pixel,pixel);
        box(0,0,w,h,Color(236,9,11,14));
        line(0,0,0,h,Color(255,58,58,60));line(0,h,w,h,Color(255,58,58,60));
        for(auto& part:opening)part();
        const int limit=std::max(0,int(std::ceil(total-page)));
        const int offset=std::clamp(manual.scroll,0,limit);
        const int left=view.left+edge;
        if(picks){
            picks->inspector={left,view.top,left+int(w*pixel),view.top+int(h*pixel)};
            picks->maxScroll=limit;
            picks->scrollPage=int(page);
        }
        auto clip=g.Save();
        g.SetClip(RectF(0,begin,w,page),CombineModeIntersect);
        SolidBrush light(ink),gray(muted);
        for(const auto& row:rows){
            float top=begin+row.top-offset,mid=top+row.height/2;
            if(top+row.height<=begin)continue;
            if(top>=bottom)break;
            if(row.icon!=Count){
                const bool chosen=manual.spot==row.icon,quiet=manual.spot!=Count && !chosen;
                if(chosen){
                    SolidBrush pick(Color(66,54,40));g.FillRectangle(&pick,RectF(pad-2,top+1,usable+4,row.height-2));
                    SolidBrush mark(Color(255,176,64));g.FillRectangle(&mark,RectF(pad-2,top+1,2.5f,row.height-2));
                }
                symbol(row.icon,pad+9,mid,-1,chosen?Color(255,176,64):quiet?Color(96,97,101):muted,.92f);
                text(row.key,chosen?heading:normal,chosen?ink:quiet?Color(120,121,125):body,pad+25,mid,usable-62);
                text(row.value,normal,quiet?Color(120,121,125):ink,pad+usable-37,mid,37,true);
                if(picks)picks->links.push_back({RECT{left,view.top+int(std::max(top,begin)*pixel),
                    left+int((pad+usable)*pixel),view.top+int(std::min(bottom,top+row.height)*pixel)},L"layer:"+std::to_wstring(int(row.icon))});
            }else if(!row.url.empty()){
                text(row.value,normal,Color(153,211,231),pad,mid,usable);
                if(picks)picks->links.push_back({RECT{left,view.top+int(std::max(top,begin)*pixel),
                    left+int((pad+usable)*pixel),view.top+int(std::min(bottom,top+row.height)*pixel)},row.url});
            }else if(row.key.empty()){
                text(row.value,small,muted,pad,mid,usable);
            }else if(row.keyHeight){
                g.DrawString(row.key.c_str(),-1,&small,RectF(pad,top,usable,row.keyHeight),nullptr,&gray);
                g.DrawString(row.value.c_str(),-1,&normal,
                    RectF(pad,top+row.keyHeight,usable,row.height-row.keyHeight),nullptr,&light);
            }else{
                text(row.key,normal,muted,pad,mid,usable);
                text(row.value,normal,ink,pad,mid,usable,true);
            }
        }
        g.Restore(clip);
        if(limit && page>2){
            float grip=std::clamp(page*page/(page+limit),std::min(20.f,page-1),page-1);
            float start=begin+(page-grip)*offset/limit;
            line(w-4,start,w-4,start+grip,muted,2.5f);
            if(picks){
                auto bounds=[&](float a,float b){
                    return RECT{left+int((w-11)*pixel),view.top+int(a*pixel),left+int(w*pixel),view.top+int(b*pixel)};
                };
                picks->scrollTrack=bounds(begin,bottom);
                picks->scrollThumb=bounds(start,start+grip);
            }
        }
        if(active){
            line(pad,h-36,w-pad,h-36,divider);
            text(reportSource(*active,id,note,now),small,muted,pad,h-18,span-49);
            if(active->item.utc)text(c.timeLabel(active->item.utc),small,muted,w-pad-56,h-18,56,true);
        }
        g.Restore(placed);
    }
