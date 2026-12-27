#pragma once
// Private to brakeCAD. Keep the established brake detail sets separate.
struct NativeHousing : Native {
    static void emit(Items& out,const std::string& name,Mat mat,const Body& part,const char*){
        // Retain the original boolean trims. Re-fitting these UV curves
        // can create a self-intersecting wire at the drafted claw lip.
        auto solid=pack_design::cad::single(part.shape);
        valid(solid,name);
        matched(out,name,solid,mat);
    }
    static Body socket(P p,bool front){
        return {p2::revolve(p.x,brakeMount::seat(front),p.y,brakeMount::socketProfile(front))};
    }

    // A support plane for these short stacks either contains a section
    // edge, or touches three different sections. Construct its entire
    // outline from the authored profiles before sewing to its neighbours.
    // Keep coplanar contacts in a single plane, including the long lands.
    static Body supportShell(const Bands& profiles){
        Loop pts;
        std::vector<size_t> ring;
        V middle{};
        for(size_t i=0;i<profiles.size();++i)for(auto p:profiles[i]){
            pts.push_back(p);
            ring.push_back(i);
            middle+=p;
        }
        middle/=double(pts.size());
        BRepBuilderAPI_Sewing sew(1.e-6);
        std::set<std::vector<size_t>> seen;
        auto tangent=[&](V p,V normal){
            double mag=length(normal);
            if(mag<1.e-8)return;
            normal/=mag;
            if(dot(normal,middle-p)>0.)normal=-normal;
            for(V q:pts)if(dot(normal,q-p)>1.e-8)return;
            std::vector<size_t> contacts;
            V centre{};
            for(size_t i=0;i<pts.size();i++)if(std::abs(dot(normal,pts[i]-p))<=1.e-8){
                contacts.push_back(i);
                centre+=pts[i];
            }
            if(contacts.size()<3||!seen.insert(contacts).second)return;
            centre/=double(contacts.size());
            auto u=normalize(pts[contacts[0]]-centre),v=cross(normal,u);
            auto angle=[&](size_t i){
                V d=pts[i]-centre;
                return std::atan2(dot(d,v),dot(d,u));
            };
            std::sort(contacts.begin(),contacts.end(),[&](size_t a,size_t b){return angle(a)<angle(b);});
            BRepBuilderAPI_MakePolygon wire;
            for(auto i:contacts)wire.Add(pt(pts[i]));
            wire.Close();
            sew.Add(BRepBuilderAPI_MakeFace(wire.Wire()).Face());
        };
        for(const auto& section:profiles)for(size_t i=0;i<section.size();++i){
            V p=section[i],edge=section[(i+1)%section.size()]-p;
            for(V q:pts)tangent(p,cross(edge,q-p));
        }
        for(size_t i=0;i<pts.size();++i)for(size_t j=i+1;j<pts.size();++j){
            if(ring[j]==ring[i])continue;
            for(size_t k=j+1;k<pts.size();++k)if(ring[j]!=ring[k])
                tangent(pts[i],cross(pts[j]-pts[i],pts[k]-pts[i]));
        }
        return {closeSolid(sew)};
    }
    static void lands(Bands& sections,const brakeDetail::Boss& b){
        for(double y:{b.low,b.high}){
            auto& row=sections.emplace_back();
            for(auto p:ellipse(b.centre,{b.r,b.r},b.n))row.push_back({p.x,y,p.y});
        }
    }
    static Body dress(const Body& frame){return frame;}
    static Body bracket(const Body&,brakeDetail::Boss a,brakeDetail::Boss b,const Poly& shoulder,
                        double lo,double hi,double r,bool flip){
        auto sections=plateBands(shoulder,lo,hi,r);
        if(flip)for(auto& loop:sections)for(auto& p:loop)p.z=-p.z;
        lands(sections,a);
        lands(sections,b);
        return supportShell(sections);
    }
    static Body tower(const std::vector<brakeDetail::Boss>& bosses){
        Bands sections;
        for(auto& b:bosses)lands(sections,b);
        return supportShell(sections);
    }
    static Body faceUnion(const Body& claw,const Body& lip){
        // Joining the broad face first can lose the raised bar even
        // though the kernel returns a valid solid. Check the two wings.
        auto face=lip+claw;
        BRepClass3d_SolidClassifier test(face.shape);
        for(double z:{-50.,50.}){
            test.Perform({145.,11.,z},1.e-6);
            if(test.State()!=TopAbs_IN)throw std::runtime_error("Missing rear caliper lip");
        }
        return face;
    }
    static Body flatPlate(Poly p,double lo,double hi,double r){
        return plate(p,-hi,-lo,r).Rotate(-90.);
    }
    static Body join(const std::vector<Body>& pieces){
        return Body::combine<BRepAlgoAPI_Fuse>(pieces);
    }
    static Body drill(P p,double r,double lo,double hi,int sides){
        // Preserve the clocked walls of the two cavities and small ribs.
        if(sides<=40)return {prismXZ(ellipse(p,{r,r},sides),lo,hi)};
        return Native::drill(p,r,lo,hi,sides);
    }

    // Envelope of two parallel bosses with a common base plane. Both
    // sketches have the same angular stations. At each edge normal the
    // larger support selects the outer wall. Changes of support give the
    // two common tangents. The roof is ruled between exposed edges of the
    // short boss and the corresponding edges of the tall one.
    static Body envelope(P a,P b,double ra,double rb,double low,double highA,double highB,int n){
        if(!(low<highB&&highB<=highA))throw std::logic_error("Actuator boss planes");
        auto u=ellipse(a,{ra,ra},n),v=ellipse(b,{rb,rb},n);
        auto outer=[&](int i){
            auto normal=polar(1.,(i+.5)*2.*pi/n);
            return dot(v[i]-u[i],normal)>0.;
        };
        BRepBuilderAPI_Sewing sew(1.e-6);
        auto at=[](P p,double y){return V{p.x,y,p.y};};
        auto face=[&](const Loop& loop){
            BRepBuilderAPI_MakePolygon wire;
            for(auto p:loop)wire.Add(pt(p));
            wire.Close();
            sew.Add(BRepBuilderAPI_MakeFace(wire.Wire()).Face());
        };
        Poly outline;
        int tangents=0;
        auto wall=[&](P p,double top,P q,double end){
            outline.push_back(p);
            if(highA!=highB)face({at(p,low),at(q,low),at(q,end),at(p,top)});
        };
        for(int i=0;i<n;++i){
            int j=(i+1)%n;
            if(outer(i)){
                wall(v[i],highB,v[j],highB);
                if(highA!=highB)face({at(u[i],highA),at(u[j],highA),at(v[j],highB),at(v[i],highB)});
            }else wall(u[i],highA,u[j],highA);
            if(outer(i)==outer(j))continue;
            ++tangents;
            if(outer(i))wall(v[j],highB,u[j],highA);
            else wall(u[j],highA,v[j],highB);
        }
        if(tangents!=2)throw std::logic_error("Missing actuator tangents");
        if(highA==highB)return {prismXZ(outline,low,highA)};
        Loop floor,roof;
        for(auto p:outline)floor.push_back(at(p,low));
        for(auto p:u)roof.push_back(at(p,highA));
        face(floor);
        face(roof);
        return {closeSolid(sew)};
    }
};
// Split the two rolled regions away from the planar centre. Leaving all
// nine courses on the same trimmed face makes the first moment sensitive
// to the parametrization of the mirrored cut.
struct NativeInboard : NativeHousing {
    static Body plate(const Poly& p,double lo,double hi,double roll){
        auto grid=plateBands(p,lo,hi,roll);
        BRepBuilderAPI_Sewing sew(1.e-6);
        auto plane=[&](const Loop& path){
            BRepBuilderAPI_MakePolygon wire;
            for(auto q:path)wire.Add(pt(q));
            wire.Close();
            sew.Add(BRepBuilderAPI_MakeFace(wire.Wire()).Face());
        };
        size_t a=grid.size()/2-1,b=a+1;
        for(size_t i=0;i<p.size();++i){
            size_t j=(i+1)%p.size();
            plane({grid[a][i],grid[a][j],grid[b][j],grid[b][i]});
            for(size_t base:{size_t(0),b}){
                Bands band;
                for(size_t k=0;k<=a;++k)band.push_back({grid[base+k][i],grid[base+k][j]});
                sew.Add(ruledPatch(band));
            }
        }
        plane(grid.front());plane(grid.back());
        return {closeSolid(sew)};
    }
};
template<class AddSet> void housingModules(const Setup& s,const AddSet& addSet){
    using Housing=brakeDetail::Housing<NativeHousing>;
    auto save=[&](const Items& all,std::string axle){
        for(std::string hand:{"R","L"}){
            Items items;
            for(const auto& part:all)if(part.name.ends_with(" "+hand))items.push_back(part);
            addSet("brake-housings-"+axle+(hand=="R"?"-r.step":"-l.step"),
                   "P2 | estimated "+axle+" brake housings "+hand,items);
        }
    };
    {
        Items front;
        Details d{front,s.front};
        d.add("caliper proxy",Gold,Housing::outboard());
        d.add("caliper inboard casting",Gold,brakeDetail::Housing<NativeInboard>::inboard());
        save(front,"front");
    }
    Items rear;
    brakeDetail::Details<NativeHousing> d{rear,s.rear};
    d.add("slider bracket",Gold,Housing::rearCarrier([](P,double){}));
    auto claw=Housing::rearShell();
    for(double sign:{-1.,1.})claw=Housing::earLand(claw,brakeDetail::motorEar(sign));
    d.add("caliper proxy",Gold,Housing::ports(claw));
    d.add("parking brake actuator",Seal,Housing::actuator());
    d.add("parking brake actuator lid",Black,Housing::lid());
    save(rear,"rear");
}
