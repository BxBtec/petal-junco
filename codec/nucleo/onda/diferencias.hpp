// Diferencias enteras de primer a cuarto orden. Selección en fragmentos
// de ocho pares distribuidos por el bloque. Se envía una decisión por canal.
#pragma once
namespace onda {
inline Predictor polynomial(int order){
    check(order>=0 && order<=4,"Grado de diferencias inválido");
    constexpr I weights[][4]={{},{1},{2,-1},{3,-3,1},{4,-6,4,-1}};
    Predictor p;p.n=order;p.fixed=true;
    for(int j=0;j<4;j++)p.a[j]=weights[order][j]*(1<<Q);
    return p;
}
inline Predictor choose_poly(const I* x,int n){
    if(n<8)return polynomial(0);
    D energy[5]{};
    for(int base=0;base+8<=n;base+=64){
        D m0=0,m1=0,m2=0,m3=0,m4=0;
        for(int i=base;i<base+8;i++){
            I a=x[i],b=x[i-1],c=x[i-2],d=x[i-3],e=x[i-4];
            // Cada entrada está acotada por los 25 bits de la diferencia.
            m0+=std::abs(a);m1+=std::abs(a-b);m2+=std::abs(a-2*b+c);
            m3+=std::abs(a-3*(b-c)-d);m4+=std::abs(a-4*(b+d)+6*c+e);
        }
        energy[0]+=m0;energy[1]+=m1;energy[2]+=m2;energy[3]+=m3;energy[4]+=m4;
    }
    return polynomial(int(std::min_element(energy,energy+5)-energy));
}
template<int R,bool INV>
inline void polynomial_step(I* __restrict x,I* __restrict r,int n){
    if constexpr(R==0){
        if constexpr(INV)std::memcpy(x,r,4*n);
        else std::memcpy(r,x,4*n);
        return;
    }
    if constexpr(INV){
        U a=U(x[-1]),b=U(x[-2]),c=U(x[-3]),d=U(x[-4]);
        U s0=a,s1=a-b,s2=a-2*b+c,s3=a-3*b+3*c-d;
        for(int i=0;i<n;i++){
            U q=r[i];
            if constexpr(R>=4)q=s3+=q;
            if constexpr(R>=3)q=s2+=q;
            if constexpr(R>=2)q=s1+=q;
            s0+=q;x[i]=I(s0);
        }
    }else{
        for(int i=0;i<n;i++){
            U a=x[i],b=x[i-1],c=x[i-2],d=x[i-3],e=x[i-4];
            if constexpr(R==1)r[i]=I(a-b);
            if constexpr(R==2)r[i]=I(a-2*b+c);
            if constexpr(R==3)r[i]=I(a-3*b+3*c-d);
            if constexpr(R==4)r[i]=I(a-4*b+6*c-4*d+e);
        }
    }
}
template<bool INV>
inline void differences(I* x,I* r,int n,int order){
    switch(order){
        case 0:return polynomial_step<0,INV>(x,r,n);
        case 1:return polynomial_step<1,INV>(x,r,n);
        case 2:return polynomial_step<2,INV>(x,r,n);
        case 3:return polynomial_step<3,INV>(x,r,n);
        case 4:return polynomial_step<4,INV>(x,r,n);
    }
    throw std::runtime_error("Grado de diferencias inválido");
}
}
