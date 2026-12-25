// Rims turn across the sheet at the ends of the returns. Smooth the
// inward offset around tight bends, letting the contributions of opposing
// cuts cancel in narrow lands. Positions remain common at shared borders.
struct ReturnField{
    struct Node{
        V point,step;
        double form=1.;
    };
    std::vector<Node> nodes;
    std::map<Key,size_t> index;
    std::map<std::array<int,3>,std::vector<size_t>> cells;
    double spacing;
    std::array<int,3> bin(V pt)const{
        return {int(std::floor(pt.x/spacing)),int(std::floor(pt.y/spacing)),int(std::floor(pt.z/spacing))};
    }
    ReturnField(const std::vector<Patch>& shapes,const std::vector<Side>& edges,
                std::vector<Patch>& all,double gauge){
        double sigma=3.3*gauge;
        spacing=5.*sigma;
        for(auto& p:shapes)for(auto& row:p.poles)for(V v:row){
            if(index.emplace(key(v),nodes.size()).second){
                cells[bin(v)].push_back(nodes.size());
                nodes.push_back({v,V{0.,0.,0.}});
            }
        }
        for(auto& e:edges){
            auto& p=shapes[e.patch];
            auto rim=border(p,e.edge);
            auto back=border(all[shapes.size()+e.patch],e.edge);
            auto& r=p.poles;
            auto inwards=[&](size_t i){
                size_t j=e.edge<2?i:rim.size()-1-i;
                return e.edge==0?r[j][1]:e.edge==1?r[r.size()-2][j]:
                       e.edge==2?r[j][r[j].size()-2]:r[1][j];
            };
            for(size_t i=0;i+1<rim.size();++i){
                auto a=rim[i],b=rim[i+1];
                V d=normalize(normalize(back[i]-a)+normalize(back[i+1]-b));
                V n=cross(d,b-a);
                if(dot(inwards(i)+inwards(i+1)-a-b,n)<0.)n=-n;
                int count=std::max(1,int(std::ceil(length(b-a)/(.75*sigma))));
                n*=gauge/(double(count)*sigma*std::sqrt(2.*pi));
                for(int k=0;k<count;++k){
                    auto q=blend(a,b,(k+.5)/count);
                    auto [x,y,z]=bin(q);
                    for(int i=x-1;i<=x+1;++i)for(int j=y-1;j<=y+1;++j)for(int h=z-1;h<=z+1;++h){
                        auto it=cells.find({i,j,h});if(it==cells.end())continue;
                        for(auto id:it->second){
                            auto& v=nodes[id];
                            auto w=v.point-q;
                            double a=(dot(w,w)-.28*sqr(dot(w,d)))/sqr(sigma);
                            if(a<17.)v.step+=n*std::exp(-a*.5);
                        }
                    }
                }
            }
        }
        // Free edges meeting in an acute tip leave progressively less
        // room for a square return. Draw these together over the remaining
        // flange depth and keep all coincident corners registered.
        for(auto& e:edges){
            auto rim=border(shapes[e.patch],e.edge);
            auto back=border(all[shapes.size()+e.patch],e.edge);
            auto& r=shapes[e.patch].poles;
            for(size_t i=0;i<rim.size();++i){
                size_t j=e.edge<2?i:rim.size()-1-i;
                V v=e.edge==0?r[j][1]:e.edge==1?r[r.size()-2][j]:
                    e.edge==2?r[j][r[j].size()-2]:r[1][j];
                auto t=rim[std::min(rim.size()-1,i+1)]-rim[i?i-1:0];
                auto inward=normalize(cross(back[i]-rim[i],t));
                if(dot(v-rim[i],inward)<0.)inward=-inward;
                auto& p=nodes[index.at(key(rim[i]))];
                double factor=ease((dot(p.step,inward)/gauge-.22)/.49);
                p.form=std::min(p.form,factor);
            }
        }
        for(size_t h=0;h<shapes.size();++h){
            auto& back=all[h+shapes.size()];
            for(size_t i=0;i<back.poles.size();++i)
                for(size_t j=0;j<back.poles[i].size();++j)
                    back.poles[i][j]+=at(shapes[h].poles[i][j]);
        }
    }
    V at(V p)const{return nodes[index.at(key(p))].step;}
    Path row(V outside,V inside,V original)const{
        auto shift=at(original),d=inside-outside-shift;
        double w=nodes[index.at(key(original))].form;
        auto pole=[&](double h,double f){return outside+d*h+shift*mix(h,f,w);};
        return {outside,pole(.39,0.),pole(.90,0.),pole(.987,.024),pole(.997,.20),inside};
    }
};
